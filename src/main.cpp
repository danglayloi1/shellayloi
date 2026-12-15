#include <iostream>
#include <vector>
#include <sstream>
#include <string>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include <sys/wait.h>

int main() {
    std::string line;
    while(true) {
        if(isatty(STDIN_FILENO)) {
            std::cout << "shellayloi$ " << std::flush;
        }
        if(!std::getline(std::cin, line)) break;
        if(line.empty()) continue;

        pid_t child = fork();
        if(child < 0) {
            perror("fork");
            exit(1);
        }
        else if(child == 0) {
            std::vector<std::string> words = {};
            std::istringstream in(line);
            std::string word;
            while(in >> word)
                words.push_back(word);

            std::vector<char*> args = {};
            for(auto &it:words)
                args.push_back(it.data());
            args.push_back(nullptr);

            execvp(args[0], args.data());
            perror("execv");
            _exit(127);
        }
        else {
            pid_t child_wait = waitpid(child, nullptr, 0);
        }
    }
    return 0;
}