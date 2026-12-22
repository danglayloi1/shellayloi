#include "executor.h"
#include "builtins.h"
#include "expand.h"
#include <iostream>
#include <sstream>
#include <cstdio>
#include <cstdlib>
#include <unistd.h>
#include <sys/wait.h>

static std::string find_program(const std::string &name) {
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

static int run_external(Args &words) {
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
static int run_command(const Command &cmd) {
    if(!cmd.redirects.empty()) {
        std::cerr << "shellayloi: redirects not supported yet\n";
        return 1;
    }

    Args words;
    for(const std::string &raw : cmd.words) {
        words.push_back(expand_word(raw));
    }
    if(words.empty()) return 0;
    auto it = builtins.find(words[0]);
    return (it != builtins.end()) ? it->second(words) : run_external(words);
}
static int run_pipeline(const Pipeline &pl) {
    if(pl.commands.size() > 1) {
        std::cerr << "shellayloi: pipes not supported yet\n";
        return 1;
    }
    return run_command(pl.commands[0]);
}
static int run_and_or(const AndOr &ao) {
    last_status = run_pipeline(ao.pipelines[0]);
    for(std::size_t i = 1; i < ao.pipelines.size(); i++) {
        if(ao.ops[i - 1] == TokenType::AndIf && last_status) continue;
        if(ao.ops[i - 1] == TokenType::OrIf && !last_status) continue;
        last_status = run_pipeline(ao.pipelines[i]);
    }
    return last_status;
}
int run_list(const List &list) {
    for(const ListItem &item : list.items) {
        if(item.background) {
            std::cerr << "shellayloi: background jobs not supported yet (running in foreground)\n";
        }
        last_status = run_and_or(item.and_or);
    }
    return last_status;
}

int last_status = 0;