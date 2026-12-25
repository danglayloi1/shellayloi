#include "executor.h"
#include "lexer.h"
#include "parser.h"
#include "jobs.h"
#include <iostream>
#include <climits>
#include <unistd.h>
#include <signal.h>
#include <stdexcept>
#include <cstdlib>

std::string make_prompt() {
    char buf[PATH_MAX];
    if(getcwd(buf, sizeof buf) == nullptr)
        return "shellayloi$ ";
    std::string folder = buf;
    const char *value = getenv("HOME");
    std::string home;
    home = (value) ? value : "";
    if(!home.empty()) {
        if(folder.find(home) == 0 && (folder.size() == home.size() || folder[home.size()] == '/'))
            folder = "~" + folder.substr(home.size());
    }
    return "shellayloi: " + folder + "$ ";
}

int main(int argc, char *argv[]) {
    if(argc > 1 && std::string(argv[1]) == "--tokens") {
        std::string line;
        while(std::getline(std::cin, line)) {
            try {
                for(const Token &t : lex(line)) {
                    std::cout << token_name(t.type);
                    if(t.type == TokenType::Word) std::cout << "(" << t.text << ")";
                    if(t.fd != -1) std::cout << "[fd=" << t.fd << "]";
                    std::cout << " ";
                }
                std::cout << "\n";
            } catch(const std::runtime_error &e) {
                std::cout << "error: " << e.what() << "\n";
            }
        }
        return 0;
    }

    if(argc > 1 && std::string(argv[1]) == "--ast") {
        std::string line;
        while(std::getline(std::cin, line)) {
            try {
                auto tokens = lex(line);
                if(tokens.empty()) continue;
                List list = parse(tokens);
                std::cout << dump(list) << "\n";
            } catch(const std::runtime_error &e) {
                std::cout << "error: " << e.what() << "\n";
            }
        }
        return 0;
    }

    if(isatty(0)) {
        interactive = true;
        shell_pgid = getpid();
        setpgid(0, 0);
        tcsetpgrp(0, shell_pgid);
        set_job_signals(SIG_IGN);
    }

    std::string line;
    while(true) {
        reap_jobs();
        if(interactive) {
            std::cout << make_prompt() << std::flush;
        }

        if(!std::getline(std::cin, line)) break;
        line_no++;
        if(line.empty()) continue;
        
        try {
            auto tokens = lex(line);
            if(tokens.empty()) continue;

            List list = parse(tokens);
            last_status = run_list(list);
        }
        catch(const std::runtime_error &e) {
            std::cerr << "shellayloi: " << e.what() << "\n";
            last_status = 2;
        }
    }
    return last_status;
}