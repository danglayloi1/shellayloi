#include "executor.h"
#include "builtins.h"
#include "expand.h"
#include "jobs.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fcntl.h>
#include <iostream>
#include <signal.h>
#include <sstream>
#include <sys/wait.h>
#include <unistd.h>

using Assigns = std::vector<std::pair<std::string, std::string>>;

void set_job_signals(void (*action)(int)) {
    for (int sig : {SIGINT, SIGQUIT, SIGTSTP, SIGTTIN, SIGTTOU})
        signal(sig, action);
}

static std::string find_program(const std::string &name) {
    if (name.empty())
        return "";
    if (name.find('/') != std::string::npos)
        return name;
    const char *value = getenv("PATH");
    std::string path;
    if (value == nullptr)
        path = "";
    else
        path = value;
    std::istringstream in(path);
    std::string folder;
    std::string candidate;
    while (std::getline(in, folder, ':')) {
        if (folder.empty())
            folder = ".";
        candidate = folder + "/" + name;
        if (access(candidate.c_str(), X_OK) == 0)
            return candidate;
    }
    return "";
}
static bool move_fd(int fd, int slot, const std::string &what) {
    if (fd == slot)
        return true;
    if (dup2(fd, slot) < 0) {
        perror(("shellayloi: " + what).c_str());
        close(fd);
        return false;
    }
    close(fd);
    return true;
}
static bool apply_redirects(const std::vector<Redirect> &rs) {
    for (const Redirect &r : rs) {
        switch (r.op) {
        case TokenType::Less:
        case TokenType::Great:
        case TokenType::DGreat: {
            int flags = (r.op == TokenType::Less)    ? O_RDONLY
                        : (r.op == TokenType::Great) ? O_WRONLY | O_CREAT | O_TRUNC
                                                     : O_WRONLY | O_CREAT | O_APPEND;
            int fd = open(r.target.c_str(), flags, 0644);
            if (fd < 0) {
                std::string msg = "shellayloi: " + r.target;
                perror(msg.c_str());
                return false;
            }
            if (!move_fd(fd, r.fd, r.target))
                return false;
            break;
        }
        case TokenType::AndGreat: {
            int fd = open(r.target.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0644);
            if (fd < 0) {
                std::string msg = "shellayloi: " + r.target;
                perror(msg.c_str());
                return false;
            }
            if (dup2(fd, 2) < 0) {
                std::string msg = "shellayloi: " + r.target;
                perror(msg.c_str());
                close(fd);
                return false;
            }
            if (!move_fd(fd, 1, r.target))
                return false;
            break;
        }
        case TokenType::GreatAnd:
        case TokenType::LessAnd: {
            if (r.target == "-") {
                close(r.fd);
                break;
            }
            if (!is_number(r.target) || r.target.size() > 3) {
                std::cerr << "shellayloi: " << r.target << ": ambiguous redirect\n";
                return false;
            }
            int src = std::stoi(r.target);
            if (dup2(src, r.fd) < 0) {
                perror(("shellayloi: " + r.target).c_str());
                return false;
            }
            break;
        }
        default:
            return false;
        }
    }
    return true;
}
[[noreturn]] static void exec_child(Assigns &assigns, Args &words,
                                    const std::vector<Redirect> &redirects) {
    if (!apply_redirects(redirects))
        _exit(1);
    if (words.empty())
        _exit(0);
    auto it = builtins.find(words[0]);
    if (it != builtins.end()) {
        int rc = it->second(words);
        std::cout.flush();
        _exit(rc);
    }
    std::string path = find_program(words[0]);
    if (path.empty()) {
        std::cerr << words[0] << ": command not found\n";
        _exit(127);
    }
    std::vector<char *> args = {};
    for (auto &it : words)
        args.push_back(it.data());
    args.push_back(nullptr);

    for (auto &[n, v] : assigns)
        setenv(n.c_str(), v.c_str(), 1);
    execv(path.c_str(), args.data());
    perror("execv");
    _exit(126);
}
int decode_status(int status) {
    if (WIFEXITED(status))
        return WEXITSTATUS(status);
    if (WIFSIGNALED(status))
        return 128 + WTERMSIG(status);
    return 0;
}

static bool parse_assignment(const std::string &raw, std::string &name, std::string &value_raw) {
    std::size_t eq = raw.find('=');
    if (eq == std::string::npos || eq == 0)
        return false;
    name = raw.substr(0, eq);
    if (!valid_name(name))
        return false;
    value_raw = raw.substr(eq + 1);
    return true;
}
static void prepare(const Command &cmd, Assigns &assigns, Args &words,
                    std::vector<Redirect> &redirects) {
    std::size_t k = 0;
    for (; k < cmd.words.size(); k++) {
        std::string name, value_raw;
        if (!parse_assignment(cmd.words[k], name, value_raw))
            break;
        assigns.push_back({name, expand_fields(value_raw, false)[0]});
    }
    for (; k < cmd.words.size(); k++) {
        for (const std::string &f : expand_fields(cmd.words[k]))
            words.push_back(f);
    }
    for (const Redirect &r : cmd.redirects) {
        std::vector<std::string> f = expand_fields(r.target);
        if (f.size() != 1)
            throw std::runtime_error(r.target + ": ambiguous redirect");
        Redirect copy = r;
        copy.target = f[0];
        redirects.push_back(copy);
    }
}
static std::string job_text(const std::vector<Command> &cmds) {
    std::string s;
    for (size_t i = 0; i < cmds.size(); i++) {
        if (i > 0)
            s += " | ";
        for (size_t j = 0; j < cmds[i].words.size(); j++) {
            if (j > 0)
                s += ' ';
            s += cmds[i].words[j];
        }
    }
    return s;
}
static int launch_job(const std::vector<Command> &cmds, bool background = false) {
    pid_t pgid = 0;
    std::vector<pid_t> pids;
    int prev_read = -1;
    bool failed = false;
    Assigns assigns;
    for (std::size_t i = 0; i < cmds.size(); i++) {
        bool last = (i == cmds.size() - 1);
        int fd[2];
        if (!last && pipe(fd) < 0) {
            perror("pipe");
            if (prev_read != -1)
                close(prev_read);
            failed = true;
            break;
        }
        pid_t pid = fork();
        if (pid < 0) {
            perror("fork");
            if (prev_read != -1)
                close(prev_read);
            if (!last) {
                close(fd[0]);
                close(fd[1]);
            }
            failed = true;
            break;
        }
        if (pid == 0) {
            setpgid(0, pgid);
            if (interactive && !background)
                tcsetpgrp(0, getpgrp());
            set_job_signals(SIG_DFL);
            if (prev_read != -1) {
                dup2(prev_read, 0);
                close(prev_read);
            }
            if (!last) {
                close(fd[0]);
                dup2(fd[1], 1);
                close(fd[1]);
            }
            Args words;
            std::vector<Redirect> redirects;
            try {
                prepare(cmds[i], assigns, words, redirects);
            } catch (const std::runtime_error &e) {
                std::cerr << "shellayloi: " << e.what() << "\n";
                return 1;
            }
            if (background && !interactive && i == 0) {
                int dn = open("/dev/null", O_RDONLY);
                if (dn >= 0) {
                    dup2(dn, 0);
                    close(dn);
                }
            }
            exec_child(assigns, words, redirects);
        } else {
            if (pgid == 0)
                pgid = pid;
            setpgid(pid, pgid);
            if (prev_read != -1) {
                close(prev_read);
            }
            if (!last) {
                close(fd[1]);
                prev_read = fd[0];
            }
            pids.push_back(pid);
        }
    }
    if (pids.empty())
        return 1;
    Job job;
    job.pgid = pgid;
    job.pids = pids;
    job.last_pid = pids.back();
    job.text = job_text(cmds);
    Job &j = add_job(job);
    if (background) {
        if (interactive)
            std::cerr << "[" << j.id << "] " << j.last_pid << "\n";
        return 0;
    }
    return failed ? 1 : foreground_job(j, false);
}
static int run_with_redirects(const std::vector<Redirect> &redirects,
                              const std::function<int()> &body) {
    std::vector<int> slots;
    for (const Redirect &r : redirects) {
        slots.push_back(r.fd);
        if (r.op == TokenType::AndGreat)
            slots.push_back(2);
    }
    std::sort(slots.begin(), slots.end());
    slots.erase(std::unique(slots.begin(), slots.end()), slots.end());

    std::vector<std::pair<int, int>> saved;
    for (int s : slots)
        saved.push_back({s, fcntl(s, F_DUPFD_CLOEXEC, 10)});

    std::cout.flush();
    bool ok = apply_redirects(redirects);
    int rc = ok ? body() : 1;
    std::cout.flush();

    for (auto [s, copy] : saved) {
        if (copy >= 0) {
            dup2(copy, s);
            close(copy);
        } else
            close(s);
    }
    return rc;
}
static void set_var(const std::string &name, const std::string &value) {
    if (getenv(name.c_str()))
        setenv(name.c_str(), value.c_str(), 1);
    else
        shell_vars[name] = value;
}
static int run_command(const Command &cmd) {
    Args words;
    Assigns assigns;
    std::vector<Redirect> redirects;
    try {
        prepare(cmd, assigns, words, redirects);
    } catch (const std::runtime_error &e) {
        std::cerr << "shellayloi: " << e.what() << "\n";
        return 1;
    }
    if (words.empty()) {
        return run_with_redirects(redirects, [&] {
            for (auto &[n, v] : assigns)
                set_var(n, v);
            return 0;
        });
    }
    auto it = builtins.find(words[0]);
    if (it != builtins.end())
        return run_with_redirects(redirects, [&] { return it->second(words); });
    return launch_job({cmd});
}
static int run_pipeline(const Pipeline &pl) {
    if (pl.commands.size() == 1)
        return run_command(pl.commands[0]);
    return launch_job(pl.commands);
}
static int run_and_or(const AndOr &ao) {
    last_status = run_pipeline(ao.pipelines[0]);
    for (std::size_t i = 1; i < ao.pipelines.size(); i++) {
        if (ao.ops[i - 1] == TokenType::AndIf && last_status)
            continue;
        if (ao.ops[i - 1] == TokenType::OrIf && !last_status)
            continue;
        last_status = run_pipeline(ao.pipelines[i]);
    }
    return last_status;
}
int run_list(const List &list) {
    for (const ListItem &item : list.items) {
        if (item.background) {
            if (item.and_or.pipelines.size() == 1) {
                last_status = launch_job(item.and_or.pipelines[0].commands, true);
                continue;
            }
            std::cerr << "shellayloi: background jobs not supported yet (running in foreground)\n";
        }
        last_status = run_and_or(item.and_or);
    }
    return last_status;
}

int last_status = 0;
bool interactive = false;
pid_t shell_pgid = 0;
int line_no = 0;
std::unordered_map<std::string, std::string> shell_vars;
std::unordered_map<std::string, std::string> aliases;