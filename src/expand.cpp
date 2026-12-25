#include "expand.h"
#include "shell.h"
#include <cstdlib>
#include <stdexcept>
#include <cctype>

static std::string lookup(const std::string &name) {
    const char *value = getenv(name.c_str());
    return value ? value : "";
}

static std::string expand_dollar(const std::string &raw, std::size_t &i) {
    if(i + 1 == raw.size()) {
        i += 1;
        return "$";
    }
    if(raw[i + 1] == '?') {
        i += 2;
        return std::to_string(last_status);
    }
    if(raw[i + 1] == '{') {
        std::size_t close = raw.find('}', i + 2);
        if(close == std::string::npos) {
            throw std::runtime_error("bad substitution");
        }
        std::string name = raw.substr(i + 2, close - i - 2);
        i = close + 1;
        return lookup(name);
    }
    if(std::isalpha((unsigned char)raw[i + 1]) || raw[i + 1] == '_') {
        std::size_t j = i + 1;
        while(j < raw.size() && (std::isalnum((unsigned char)raw[j]) || raw[j] == '_'))
            j++;
        std::string name = raw.substr(i + 1, j - i - 1);
        i = j;
        return lookup(name);
    }
    i += 1;
    return "$";
}

std::vector<std::string> expand_fields(const std::string &raw) {
    std::vector<std::string> fields;
    std::string cur;
    bool have = false;
    std::size_t i = 0;
    bool in_dq = false;

    auto add = [&](const std::string &s) {
        cur += s; have = true;
    };

    if(raw == "~" || (raw.size() > 1 && raw[0] == '~' && raw[1] == '/')) {
        add(lookup("HOME"));
        i = 1;
    }
    while(i < raw.size()) {
        char c = raw[i];
        if(in_dq) {
            if(c == '"') {
                in_dq = false;
                i++;
            }
            else if(c == '\\' && i + 1 < raw.size() && (raw[i + 1] == '"' || raw[i + 1] == '\\' || raw[i + 1] == '$')) {
                add(std::string(1, raw[i + 1]));
                i += 2;
            }
            else if(c == '$') {
                add(expand_dollar(raw, i));
            }
            else {
                add(std::string(1, c));
                i++;
            }
        }
        else {
            if(c == '\'') {
                std::size_t close = raw.find('\'', i + 1);
                add(raw.substr(i + 1, close - i - 1));
                i = close + 1;
            }
            else if(c == '"') {
                have = true;
                in_dq = true;
                i++;
            }
            else if(c == '\\') {
                add(std::string(1, raw[i + 1]));
                i += 2;
            }
            else if(c == '$') {
                for(char ch : expand_dollar(raw, i)) {
                    if(ch == ' ' || ch == '\t' || ch == '\n') {
                        if(have) {
                            fields.push_back(cur); cur.clear(); have = false;
                        }
                    }
                    else {
                        cur += ch; have = true;
                    }
                }
            }
            else {
                add(std::string(1, c));
                i++;
            }
        }
    }
    if(have) fields.push_back(cur);
    return fields;
}