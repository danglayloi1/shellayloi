#include "expand.h"
#include <cstdlib>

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