#include "builtins.h"
#include "jobs.h"
#include "plugin_api.h"
#include <cctype>
#include <climits>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <algorithm>
#include <signal.h>
#include <unistd.h>
#include <dlfcn.h>

std::unordered_map<std::string, Builtin> plugin_builtins;
static void register_plugin_builtin(const char *name, shellayloi_builtin_fn fn) {
    plugin_builtins[name] = [fn](const Args &words) {
        std::vector<std::string> copy = words;
        std::vector<char *> argv;
        for (auto &w : copy) argv.push_back(w.data());
        argv.push_back(nullptr);
        int rc = fn((int)copy.size(), argv.data());
        fflush(stdout);
        return rc;
    };
}

int builtin_load(const Args &words) {
    if (words.size() != 2) {
        std::cerr << "shellayloi: load: usage: load PATH\n";
        return 2;
    }
    void *handle = dlopen(words[1].c_str(), RTLD_NOW);
    if (!handle) {
        std::cerr << "shellayloi: load: " << dlerror() << "\n";
        return 1;
    }
    using init_fn = void (*)(shellayloi_register_fn);
    auto init = reinterpret_cast<init_fn>(dlsym(handle, "shellayloi_plugin_init"));
    if (!init) {
        std::cerr << "shellayloi: load: " << words[1] << ": not a shellayloi plugin\n";
        dlclose(handle);
        return 1;
    }
    init(register_plugin_builtin);
    return 0;
}
int builtin_exit(const Args &words) {
    static int warned_line = -10;
    if (interactive && has_stopped_jobs() && warned_line != line_no - 1) {
        std::cerr << "shellayloi: There are stopped jobs\n";
        warned_line = line_no;
        return 1;
    }
    if (words.size() > 1 && is_number(words[1]))
        std::exit(std::stoi(words[1]));
    std::exit(last_status);
}
int builtin_cd(const Args &words) {
    const char *target;
    if (words.size() == 1) {
        target = getenv("HOME");
        if (target == nullptr) {
            std::cerr << "cd: HOME not set\n";
            return 1;
        }
    } else if (words[1] == "-") {
        target = getenv("OLDPWD");
        if (target == nullptr) {
            std::cerr << "cd: OLDPWD not set\n";
            return 1;
        }
    } else
        target = words[1].c_str();

    char buf[PATH_MAX];
    if (getcwd(buf, sizeof buf) == nullptr) {
        perror("cd");
        return 1;
    }
    std::string old = buf;
    if (chdir(target) != 0) {
        perror("cd");
        return 1;
    }
    if (getcwd(buf, sizeof buf) == nullptr) {
        perror("cd");
        return 1;
    }
    setenv("OLDPWD", old.c_str(), 1);
    setenv("PWD", buf, 1);
    if (words.size() > 1 && words[1] == "-")
        std::cout << buf << '\n';
    return 0;
}
int builtin_export(const Args &words) {
    int status = 0;
    for (std::size_t i = 1; i < words.size(); i++) {
        const std::string &w = words[i];
        std::size_t eq = w.find('=');
        std::string name = w.substr(0, eq);
        if (!valid_name(name)) {
            std::cerr << "shellayloi: export: `" << w << "': not a valid identifier\n";
            status = 1;
            continue;
        }
        if (eq != std::string::npos) {
            setenv(name.c_str(), w.substr(eq + 1).c_str(), 1);
            shell_vars.erase(name);
        } else {
            auto it = shell_vars.find(name);
            if (it != shell_vars.end()) {
                setenv(name.c_str(), it->second.c_str(), 1);
                shell_vars.erase(it);
            }
        }
    }
    return status;
}
int builtin_unset(const Args &words) {
    for (std::size_t i = 1; i < words.size(); i++) {
        unsetenv(words[i].c_str());
    }
    return 0;
}
int builtin_jobs(const Args &) {
    reap_jobs();
    for (const auto &[id, job] : jobs) {
        std::cout << "[" << id << "]  "
                  << ((job.state == JobState::Running) ? "Running" : "Stopped") << "    "
                  << job.text << "\n";
    }
    return 0;
}
int builtin_fg(const Args &words) {
    if (!interactive) {
        std::cerr << "shellayloi: fg: no job control\n";
        return 1;
    }
    Job *job = find_job(words, "fg");
    if (!job)
        return 1;
    std::cout << job->text << "\n";
    return foreground_job(*job, true);
}
int builtin_bg(const Args &words) {
    if (!interactive) {
        std::cerr << "shellayloi: bg: no job control\n";
        return 1;
    }
    Job *job = find_job(words, "bg");
    if (!job)
        return 1;
    job->state = JobState::Running;
    kill(-job->pgid, SIGCONT);
    std::cout << "[" << job->id << "]+ " << job->text << " &\n";
    return 0;
}
int builtin_alias(const Args &words) {
    if (words.size() == 1) {
        std::vector<std::string> names;
        for (const auto &[n, v] : aliases) names.push_back(n);
        std::sort(names.begin(), names.end());
        for (const auto &n : names)
            std::cout << "alias " << n << "='" << aliases[n] << "'\n";
        return 0;
    }
    int status = 0;
    for (std::size_t i = 1; i < words.size(); i++) {
        const std::string &w = words[i];
        std::size_t eq = w.find('=');
        if (eq == std::string::npos) {
            auto it = aliases.find(w);
            if (it == aliases.end()) {
                std::cerr << "shellayloi: alias: " << w << ": not found\n";
                status = 1;
            }
            else {
                std::cout << "alias " << w << "='" << it->second << "'\n";
            }
        }
        else if (eq == 0) {
            std::cerr << "shellayloi: alias: `" << w << "': invalid alias name\n";
            status = 1;
        }
        else {
            aliases[w.substr(0, eq)] = w.substr(eq + 1);
        }
    }
    return status;
}
int builtin_unalias(const Args &words) {
    if (words.size() == 1) {
        std::cerr << "shellayloi: unalias: usage: unalias [-a] name ...\n";
        return 2;
    }
    if (words[1] == "-a") {
        aliases.clear();
        return 0;
    }
    int status = 0;
    for (std::size_t i = 1; i < words.size(); i++) {
        if (aliases.erase(words[i]) == 0) {
            std::cerr << "shellayloi: unalias: " << words[i] << ": not found\n";
            status = 1;
        }
    }
    return status;
}

const std::unordered_map<std::string, Builtin> builtins = {
    {"exit", builtin_exit},   {"cd", builtin_cd},       {"export", builtin_export},
    {"unset", builtin_unset}, {"jobs", builtin_jobs},   {"fg", builtin_fg},
    {"bg", builtin_bg},       {"alias", builtin_alias}, {"unalias", builtin_unalias},
    {"load", builtin_load}
};

const Builtin *find_builtin(const std::string &name) {
    if (auto it = builtins.find(name); it != builtins.end()) return &it->second;
    if (auto it = plugin_builtins.find(name); it != plugin_builtins.end()) return &it->second;
    return nullptr;
}