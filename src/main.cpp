#include <iostream>
#include <vector>
#include <sstream>
#include <string>
#include <cstdio>
#include <cstdlib>
#include <unistd.h>
#include <sys/wait.h>

int main() {
    int last_status = 0;
    std::string line;
    while(true) {
        if(isatty(STDIN_FILENO)) {
            std::cout << "shellayloi$ " << std::flush;
        }

        if(!std::getline(std::cin, line)) break;
        if(line.empty()) continue;
        std::vector<std::string> words = {};
        std::istringstream in(line);
        std::string word;
        while(in >> word)
            words.push_back(word);
        if(words.empty()) continue;
        if(words[0] == "exit") {
            if(words.size() > 1) exit(std::stoi(words[1]));
            else return last_status;
        }

        pid_t child = fork();
        if(child < 0) {
            perror("fork");
            exit(1);
        }
        else if(child == 0) {
            std::vector<char*> args = {};
            for(auto &it:words)
                args.push_back(it.data());
            args.push_back(nullptr);

            execvp(args[0], args.data());
            perror("execvp");
            _exit(127);
        }
        else {
            int status;
            waitpid(child, &status, 0);

            if(WIFEXITED(status)) {
                last_status = WEXITSTATUS(status);
            }
            else if(WIFSIGNALED(status)) {
                last_status = 128 + WTERMSIG(status);
            }
        }
    }
    return last_status;
}