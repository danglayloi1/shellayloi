#include "executor.h"
#include <iostream>
#include <sstream>
#include <cstdio>
#include <cstdlib>
#include <unistd.h>
#include <sys/wait.h>

std::string find_program(const std::string &name) {
    if(name.empty()) return "";
    if(name.find('/') != std::string::npos) return name;
    const char *value = getenv("PATH");
    std::string path;
    if(value == nullptr) path = "";
    else path = value;
    std::istringstream in(path);
    std::string folder;
    std::string candidate;
    while(std::getline(in, folder, ':')) {
        if(folder.empty()) folder = ".";
        candidate = folder + "/" + name;
        if(access(candidate.c_str(), X_OK) == 0) return candidate;
    }
    return "";
}

int run(Args &words) {
    int cur_status = 0;
    std::string path = find_program(words[0]);
    if(path.empty()) {
        std::cerr << words[0] << ": command not found\n";
        return 127;
    }
    pid_t child = fork();
    if(child < 0) {
        perror("fork");
        return 1;
    }
    else if(child == 0) {
        std::vector<char*> args = {};
        for(auto &it:words)
            args.push_back(it.data());
        args.push_back(nullptr);

        execv(path.c_str(), args.data());
        perror("execv");
        _exit(127);
    }
    else {
        int status;
        waitpid(child, &status, 0);

        if(WIFEXITED(status)) {
            cur_status = WEXITSTATUS(status);
        }
        else if(WIFSIGNALED(status)) {
            cur_status = 128 + WTERMSIG(status);
        }
    }
    return cur_status;
}

int last_status = 0;