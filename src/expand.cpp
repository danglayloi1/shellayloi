#include "expand.h"
#include "glob.h"
#include "shell.h"
#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <dirent.h>
#include <stdexcept>

namespace {
struct Field {
    std::string text;
    std::string pat;
    bool glob = false;
};
} // namespace

static std::string lookup(const std::string &name) {
    if (const char *v = getenv(name.c_str()))
        return v;
    auto it = shell_vars.find(name);
    return it != shell_vars.end() ? it->second : "";
}

static std::string expand_dollar(const std::string &raw, std::size_t &i) {
    if (i + 1 == raw.size()) {
        i += 1;
        return "$";
    }
    if (raw[i + 1] == '?') {
        i += 2;
        return std::to_string(last_status);
    }
    if (raw[i + 1] == '{') {
        std::size_t close = raw.find('}', i + 2);
        if (close == std::string::npos) {
            throw std::runtime_error("bad substitution");
        }
        std::string name = raw.substr(i + 2, close - i - 2);
        i = close + 1;
        return lookup(name);
    }
    if (std::isalpha((unsigned char)raw[i + 1]) || raw[i + 1] == '_') {
        std::size_t j = i + 1;
        while (j < raw.size() && (std::isalnum((unsigned char)raw[j]) || raw[j] == '_'))
            j++;
        std::string name = raw.substr(i + 1, j - i - 1);
        i = j;
        return lookup(name);
    }
    i += 1;
    return "$";
}

static bool has_unescaped_glob(const std::string &s) {
    for (std::size_t i = 0; i < s.size(); i++) {
        if (s[i] == '\\') {
            i++;
            continue;
        }
        if (s[i] == '*' || s[i] == '?' || s[i] == '[')
            return true;
    }
    return false;
}
static std::string unescape(const std::string &s) {
    std::string out;
    for (std::size_t i = 0; i < s.size(); i++) {
        if (s[i] == '\\' && i + 1 < s.size())
            i++;
        out += s[i];
    }
    return out;
}
static std::vector<std::string> glob_dir(const std::string &pat) {
    std::size_t last = pat.find_last_of("/");
    std::string dir, base, prefix;
    if (last != std::string::npos) {
        dir = pat.substr(0, last);
        base = pat.substr(last + 1);
    } else {
        dir = ".";
        base = pat;
        prefix = "";
    }
    if (dir.empty())
        dir = "/";
    if (has_unescaped_glob(dir))
        return {};
    std::string real_dir = unescape(dir);
    if (last != std::string::npos)
        prefix = (real_dir == "/") ? "/" : real_dir + "/";

    std::vector<std::string> out;
    DIR *d = opendir(real_dir.c_str());
    if (!d)
        return {};
    while (dirent *e = readdir(d)) {
        std::string name = e->d_name;
        if (name == "." || name == "..")
            continue;
        if (name[0] == '.' && (base.empty() || base[0] != '.'))
            continue;
        if (glob_match(base, name))
            out.push_back(prefix + name);
    }
    closedir(d);
    std::sort(out.begin(), out.end());
    return out;
}
std::vector<std::string> expand_fields(const std::string &raw, bool split) {
    std::vector<Field> fields;
    Field cur;
    bool have = false;
    std::size_t i = 0;
    bool in_dq = false;

    auto add_quoted = [&](const std::string &s) {
        for (char ch : s) {
            if (ch == '*' || ch == '?' || ch == '[' || ch == '\\')
                cur.pat += '\\';
            cur.pat += ch;
        }
        cur.text += s;
        have = true;
    };
    auto add_plain = [&](char ch) {
        if (ch == '*' || ch == '?' || ch == '[')
            cur.glob = true;
        cur.text += ch;
        cur.pat += ch;
        have = true;
    };

    if (raw == "~" || (raw.size() > 1 && raw[0] == '~' && raw[1] == '/')) {
        add_quoted(lookup("HOME"));
        i = 1;
    }
    while (i < raw.size()) {
        char c = raw[i];
        if (in_dq) {
            if (c == '"') {
                in_dq = false;
                i++;
            } else if (c == '\\' && i + 1 < raw.size() &&
                       (raw[i + 1] == '"' || raw[i + 1] == '\\' || raw[i + 1] == '$')) {
                add_quoted(std::string(1, raw[i + 1]));
                i += 2;
            } else if (c == '$') {
                add_quoted(expand_dollar(raw, i));
            } else {
                add_quoted(std::string(1, c));
                i++;
            }
        } else {
            if (c == '\'') {
                std::size_t close = raw.find('\'', i + 1);
                add_quoted(raw.substr(i + 1, close - i - 1));
                i = close + 1;
            } else if (c == '"') {
                have = true;
                in_dq = true;
                i++;
            } else if (c == '\\') {
                add_quoted(std::string(1, raw[i + 1]));
                i += 2;
            } else if (c == '$') {
                if (!split) {
                    add_quoted(expand_dollar(raw, i));
                } else {
                    for (char ch : expand_dollar(raw, i)) {
                        if (ch == ' ' || ch == '\t' || ch == '\n') {
                            if (have) {
                                fields.push_back(cur);
                                cur = Field{};
                                have = false;
                            }
                        } else
                            add_plain(ch);
                    }
                }
            } else {
                add_plain(c);
                i++;
            }
        }
    }
    if (!split)
        return {cur.text};
    if (have)
        fields.push_back(cur);
    std::vector<std::string> result;
    for (const Field &f : fields) {
        if (f.glob) {
            std::vector<std::string> m = glob_dir(f.pat);
            if (!m.empty()) {
                result.insert(result.end(), m.begin(), m.end());
                continue;
            }
        }
        result.push_back(f.text);
    }
    return result;
}