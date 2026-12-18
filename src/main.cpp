#include "builtins.h"
#include "executor.h"
#include "expand.h"
#include "lexer.h"
#include <iostream>
#include <sstream>
#include <climits>
#include <unistd.h>

using Args = std::vector<std::string>;
using Builtin = std::function<int(const Args&)>;

Args split(const std::string &line) {
    Args words = {};
    std::istringstream in(line);
    std::string word;
    while(in >> word)
        words.push_back(word);
    return words;
}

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
    if (argc > 1 && std::string(argv[1]) == "--tokens") {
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

    std::string line;
    while(true) {
        if(isatty(STDIN_FILENO)) {
            std::cout << make_prompt() << std::flush;
        }

        if(!std::getline(std::cin, line)) break;
        if(line.empty()) continue;
        
        Args words = split(line);
        if(words.empty()) continue;
        
        expand(words);
        auto it = builtins.find(words[0]);
        if(it != builtins.end()) {
            last_status = it->second(words);
        }
        else {
            last_status = run(words);
        }
    }
    return last_status;
}