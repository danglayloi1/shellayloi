#pragma once
#include <cctype>
#include <functional>
#include <string>
#include <vector>

using Args = std::vector<std::string>;
using Builtin = std::function<int(const Args &)>;

extern int last_status;
extern bool interactive;
extern pid_t shell_pgid;
extern int line_no;

inline bool is_number(const std::string &word) {
    if (word.empty())
        return false;
    for (char c : word)
        if (!std::isdigit((unsigned char)c))
            return false;
    return true;
}
inline bool valid_name(const std::string &w) {
    if (w.empty())
        return false;
    if (std::isdigit((unsigned char)w[0]))
        return false;
    for (char c : w) {
        if (!((std::isalnum((unsigned char)c)) || (c == '_')))
            return false;
    }
    return true;
}

extern std::unordered_map<std::string, std::string> shell_vars;
extern std::unordered_map<std::string, std::string> aliases;