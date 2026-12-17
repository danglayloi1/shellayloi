#include "builtins.h"
#include "executor.h"
#include "expand.h"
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

int main() {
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