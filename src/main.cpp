#include "executor.h"
#include "jobs.h"
#include "lexer.h"
#include "parser.h"
#include "expand.h"
#include <climits>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <fstream>
#include <set>
#include <signal.h>
#include <stdexcept>
#include <unistd.h>

static std::string tilde_folder() {
    char buf[PATH_MAX];
    if (getcwd(buf, sizeof buf) == nullptr)
        return "shellayloi$ ";
    std::string folder = buf;
    const char *value = getenv("HOME");
    std::string home;
    home = (value) ? value : "";
    if (!home.empty()) {
        if (folder.find(home) == 0 && (folder.size() == home.size() || folder[home.size()] == '/'))
            folder = "~" + folder.substr(home.size());
    }
    return folder;
}
static std::string git_branch() {
    char buf[PATH_MAX];
    if (getcwd(buf, sizeof buf) == nullptr) return "";
    std::string dir = buf;
    while (true) {
        std::ifstream head(dir + "/.git/HEAD");
        if (head) {
            std::string line;
            std::getline(head, line);
            const std::string ref = "ref: refs/heads/";
            if (line.find(ref) == 0) return line.substr(ref.size());
            return line.substr(0, 7);
        }
        if (dir == "/") return "";
        std::size_t slash = dir.find_last_of('/');
        dir = (slash == 0) ? "/" : dir.substr(0, slash);
    }
}
std::string make_prompt() {
    std::string fmt = lookup("PROMPT");
    if (fmt.empty()) {
        std::string f = tilde_folder();
        return f.empty() ? "shellayloi$ " : "shellayloi: " + f + "$ ";
    }
    std::string out;
    for (std::size_t i = 0; i < fmt.size(); i++) {
        if (fmt[i] != '\\' || i + 1 == fmt.size()) {
            out += fmt[i];
            continue;
        }
        char c = fmt[++i];
        switch (c) {
            case 'w': out += tilde_folder(); break;
            case 'W': {
                std::string f = tilde_folder();
                std::size_t s = f.find_last_of('/');
                out += (s == std::string::npos || f == "/") ? f : f.substr(s + 1);
                break;
            }
            case '?': out += std::to_string(last_status); break;
            case 'u': { const char *u = getenv("USER"); out += u ? u : ""; break; }
            case 'g': { std::string b = git_branch(); if (!b.empty()) out += " (" + b + ")"; break; }
            case 'e': out += '\033'; break;
            case 'n': out += '\n'; break;
            case '\\': out += '\\'; break;
            default: out += '\\'; out += c;
        }
    }
    return out;
}

static volatile sig_atomic_t got_sigint = 0;
static void on_sigint(int) { got_sigint = 1; }

static bool is_plain_word(const Token &t) {
    return t.type == TokenType::Word && t.text.find_first_of("'\"\\") == std::string::npos;
}
static bool ends_command(TokenType t) {
    return t == TokenType::Pipe || t == TokenType::OrIf || t == TokenType::AndIf ||
           t == TokenType::Semi || t == TokenType::Amp;
}
static std::vector<Token> expand_aliases(std::vector<Token> toks) {
    std::vector<std::set<std::string>> from(toks.size());
    bool cmd_start = true;
    for (std::size_t i = 0; i < toks.size();) {
        if (cmd_start && is_plain_word(toks[i])) {
            std::string name = toks[i].text;
            auto it = aliases.find(name);
            if (it != aliases.end() && !from[i].count(name)) {
                std::set<std::string> chain = from[i];
                chain.insert(name);
                std::vector<Token> rep = lex(it->second);
                toks.erase(toks.begin() + i);
                from.erase(from.begin() + i);
                toks.insert(toks.begin() + i, rep.begin(), rep.end());
                from.insert(from.begin() + i, rep.size(), chain);
            }
        }
        cmd_start = ends_command(toks[i].type);
        i++;
    }
    return toks;
}

static void run_line(const std::string &line) {
    line_no++;
    if (line.empty())
        return;

    try {
        auto tokens = lex(line);
        if(interactive) tokens = expand_aliases(tokens);
        if (tokens.empty())
            return;

        List list = parse(tokens);
        last_status = run_list(list);
    } catch (const std::runtime_error &e) {
        std::cerr << "shellayloi: " << e.what() << "\n";
        last_status = 2;
    }
}

int main(int argc, char *argv[]) {
    if (argc > 1 && std::string(argv[1]) == "--tokens") {
        std::string line;
        while (std::getline(std::cin, line)) {
            try {
                for (const Token &t : lex(line)) {
                    std::cout << token_name(t.type);
                    if (t.type == TokenType::Word)
                        std::cout << "(" << t.text << ")";
                    if (t.fd != -1)
                        std::cout << "[fd=" << t.fd << "]";
                    std::cout << " ";
                }
                std::cout << "\n";
            } catch (const std::runtime_error &e) {
                std::cout << "error: " << e.what() << "\n";
            }
        }
        return 0;
    }

    if (argc > 1 && std::string(argv[1]) == "--ast") {
        std::string line;
        while (std::getline(std::cin, line)) {
            try {
                auto tokens = lex(line);
                if (tokens.empty())
                    continue;
                List list = parse(tokens);
                std::cout << dump(list) << "\n";
            } catch (const std::runtime_error &e) {
                std::cout << "error: " << e.what() << "\n";
            }
        }
        return 0;
    }

    if (isatty(0)) {
        interactive = true;
        shell_pgid = getpid();
        setpgid(0, 0);
        tcsetpgrp(0, shell_pgid);
        set_job_signals(SIG_IGN);

        struct sigaction sa{};
        sa.sa_handler = on_sigint;
        sigemptyset(&sa.sa_mask);
        sa.sa_flags = 0;
        sigaction(SIGINT, &sa, nullptr);

        tcgetattr(0, &shell_tmodes);

        if (const char *home = getenv("HOME")) {
            std::ifstream rc(std::string(home) + "/.shellayloirc");
            std::string l;
            while (std::getline(rc, l)) run_line(l);
        }
    }

    std::string line;
    while (true) {
        reap_jobs();
        if (interactive) {
            std::cout << make_prompt() << std::flush;
        }

        if (!std::getline(std::cin, line)) {
            if (got_sigint) {
                got_sigint = 0;
                std::cin.clear();
                clearerr(stdin);
                std::cout << "\n";
                last_status = 130;
                continue;
            }
            break;
        }
        run_line(line);
    }
    return last_status;
}