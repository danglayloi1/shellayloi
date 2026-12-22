#include "builtins.h"
#include "executor.h"
#include "expand.h"
#include "lexer.h"
#include "parser.h"
#include <iostream>
#include <sstream>
#include <climits>
#include <unistd.h>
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
                    if (t.type == TokenType::Word) std::cout << "(" << t.text << ")";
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

    std::string line;
    while(true) {
        if(isatty(STDIN_FILENO)) {
            std::cout << make_prompt() << std::flush;
        }

        if(!std::getline(std::cin, line)) break;
        if(line.empty()) continue;
        
        try {
            auto tokens = lex(line);
            if(tokens.empty()) continue;

            bool has_operator = false;
            for(const Token &t : tokens)
                if(t.type != TokenType::Word) has_operator = true;
            if(has_operator) {
                std::cerr << "shellayloi: operators not supported yet\n";   // replaced by the parser in step 3
                last_status = 2;
                continue;
            }

            Args words;
            for (const Token &t : tokens)
                words.push_back(expand_word(t.text));

            auto it = builtins.find(words[0]);
            last_status = (it != builtins.end()) ? it->second(words) : run(words);
        }
        catch (const std::runtime_error &e) {
            std::cerr << "shellayloi: syntax error: " << e.what() << "\n";
            last_status = 2;
        }
    }
    return last_status;
}