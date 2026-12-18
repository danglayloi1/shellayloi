#include "expand.h"
#include "shell.h"
#include <cstdlib>
#include <stdexcept>
#include <cctype>

static std::string lookup(const std::string &name) {
    const char *value = getenv(name.c_str());
    return value ? value : "";
}

static std::size_t expand_dollar(const std::string &raw, std::size_t i, std::string &word) {
    if(i + 1 == raw.size()) {
        word += '$';
        return i + 1;
    }
    if(raw[i + 1] == '?') {
        word += std::to_string(last_status);
        return i + 2;
    }
    if(raw[i + 1] == '{') {
        std::size_t close = raw.find('}', i + 2);
        if(close == std::string::npos) {
            throw std::runtime_error("bad substitution");
        }
        word += lookup(raw.substr(i + 2, close - i - 2));
        return close + 1;
    }
    if(std::isalpha((unsigned char)raw[i + 1]) || raw[i + 1] == '_') {
        std::size_t j = i + 1;
        while(j < raw.size() && (std::isalnum((unsigned char)raw[j]) || raw[j] == '_'))
            j++;
        word += lookup(raw.substr(i + 1, j - i - 1));
        return j;
    }
    word += '$';
    return i + 1;
}

std::string expand_word(const std::string &raw) {
    std::string word = "";
    std::size_t i = 0;
    bool in_dq = false;
    
    if(raw == "~" || (raw.size() > 1 && raw[0] == '~' && raw[1] == '/')) {
        word += lookup("HOME");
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
                word += raw[i + 1];
                i += 2;
            }
            else if(c == '$') {
                i = expand_dollar(raw, i, word);
            }
            else {
                word += c;
                i++;
            }
        }
        else {
            if(c == '\'') {
                std::size_t close = raw.find('\'', i + 1);
                word += raw.substr(i + 1, close - i - 1);
                i = close + 1;
            }
            else if(c == '"') {
                in_dq = true;
                i++;
            }
            else if(c == '\\') {
                word += raw[i + 1];
                i += 2;
            }
            else if(c == '$') {
                i = expand_dollar(raw, i, word);
            }
            else {
                word += c;
                i++;
            }
        }
    }
    return word;
}