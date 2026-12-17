#include <iostream>
#include <vector>
#include <sstream>
#include <string>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <unordered_map>
#include <climits>
#include <cctype>
#include <unistd.h>
#include <sys/wait.h>

using Args = std::vector<std::string>;
using Builtin = std::function<int(const Args&)>;

int last_status = 0;

Args split(const std::string &line) {
    Args words = {};
    std::istringstream in(line);
    std::string word;
    while(in >> word)
        words.push_back(word);
    return words;
}

int builtin_exit(const Args &words) {
    if(words.size() > 1) std::exit(std::stoi(words[1]));
    std::exit(last_status);
}
int builtin_cd(const Args &words) {
    const char* target;
    if(words.size() == 1) {
        target = getenv("HOME");
        if(target == nullptr) {
            std::cerr << "cd: HOME not set\n";
            return 1;
        }
    }
    else if(words[1] == "-") {
        target = getenv("OLDPWD");
        if(target == nullptr) {
            std::cerr << "cd: OLDPWD not set\n";
            return 1;
        }
    }
    else target = words[1].c_str();
    
    char buf[PATH_MAX];
    if(getcwd(buf, sizeof buf) == nullptr) {
        perror("cd");
        return 1;
    }
    std::string old = buf;
    if(chdir(target) != 0) {
        perror("cd");
        return 1;
    }
    if(getcwd(buf, sizeof buf) == nullptr) {
        perror("cd");
        return 1;
    }
    setenv("OLDPWD", old.c_str(), 1);
    setenv("PWD", buf, 1);
    if(words.size() > 1 && words[1] == "-") std::cout << buf << '\n';
    return 0;
}
bool valid_name(const std::string &w) {
    if(w.empty()) return false;
    if(std::isdigit((unsigned char)w[0])) return false;
    for(char c:w) {
        if(!((std::isalnum((unsigned char)c)) || (c == '_')))
            return false;
    }
    return true;
}
int builtin_export(const Args &words) {
    int status = 0;
    for(std::size_t i = 1; i < words.size(); i++) {
        const std::string &w = words[i];
        std::size_t eq = w.find('=');
        if(eq == std::string::npos) continue;
        std::string name = w.substr(0, eq);
        if(!valid_name(name)) {
            std::cerr << "export: invalid name\n";
            status = 1;
        }
        else {
            std::string value = w.substr(eq + 1);
            setenv(name.c_str(), value.c_str(), 1);
        }
    }
    return status;
}
int builtin_unset(const Args &words) {
    for(std::size_t i = 1; i < words.size(); i++) {
        unsetenv(words[i].c_str());
    }
    return 0;
}
void expand(Args &words) {
    for(std::string &w:words) {
        const char *value;
        if(w == "~") {
            value = getenv("HOME");
            w = (value) ? value : "";
            continue;
        }
        if(w.size() > 1 && w[0] == '~' && w[1] == '/') {
            value = getenv("HOME");
            w = std::string(value ? value : "") + w.substr(1);
            continue;
        }
        if(w == "$?") {
            w = std::to_string(last_status);
            continue;
        }
        std::string name;
        if(w.size() > 2 && w[0] == '$' && w[1] == '{' && w.back() == '}')
            name = w.substr(2, w.size() - 3);
        else if(w[0] == '$' && w.size() > 1)
            name = w.substr(1);
        else continue;
        value = getenv(name.c_str());
        w = (value) ? value : "";
    }
}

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

const std::unordered_map<std::string, Builtin> builtins = {
    {"exit", builtin_exit},
    {"cd", builtin_cd},
    {"export", builtin_export},
    {"unset", builtin_unset},
};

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