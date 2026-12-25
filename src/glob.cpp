#include "glob.h"
#include <bitset>
#include <vector>

namespace {

struct GlobTok {
    enum Kind { Lit, Any, Star, Class } kind;
    char ch = 0;
    std::bitset<256> set;
};

bool tok_matches(const GlobTok &t, char c) {
    switch (t.kind) {
    case GlobTok::Lit:
        return c == t.ch;
    case GlobTok::Any:
        return true;
    case GlobTok::Class:
        return t.set[(unsigned char)c];
    case GlobTok::Star:
        return true;
    }
    return false;
}

bool parse_class(const std::string &pat, std::size_t &i, GlobTok &tok) {
    std::size_t j = i + 1;
    bool negate = false;
    if (j < pat.size() && (pat[j] == '!' || pat[j] == '^')) {
        negate = true;
        j++;
    }

    std::size_t first = j;
    std::size_t close = std::string::npos;
    for (std::size_t k = first; k < pat.size(); k++) {
        if (pat[k] == ']' && k != first) {
            close = k;
            break;
        }
    }
    if (close == std::string::npos)
        return false;

    tok.kind = GlobTok::Class;
    for (std::size_t k = first; k < close; k++) {
        unsigned char lo = pat[k];
        if (k + 2 < close && pat[k + 1] == '-') {
            unsigned char hi = pat[k + 2];
            for (int c = lo; c <= hi; c++)
                tok.set[c] = true;
            k += 2;
        } else {
            tok.set[lo] = true;
        }
    }
    if (negate)
        tok.set.flip();
    i = close + 1;
    return true;
}

std::vector<GlobTok> tokenize(const std::string &pat) {
    std::vector<GlobTok> toks;
    std::size_t i = 0;
    while (i < pat.size()) {
        char c = pat[i];
        GlobTok t{};
        if (c == '*') {
            if (toks.empty() || toks.back().kind != GlobTok::Star) {
                t.kind = GlobTok::Star;
                toks.push_back(t);
            }
            i++;
        } else if (c == '?') {
            t.kind = GlobTok::Any;
            toks.push_back(t);
            i++;
        } else if (c == '\\') {
            t.kind = GlobTok::Lit;
            if (i + 1 < pat.size()) {
                t.ch = pat[i + 1];
                i += 2;
            } else {
                t.ch = '\\';
                i += 1;
            }
            toks.push_back(t);
        } else if (c == '[' && parse_class(pat, i, t)) {
            toks.push_back(t);
        } else {
            t.kind = GlobTok::Lit;
            t.ch = c;
            toks.push_back(t);
            i++;
        }
    }
    return toks;
}

} // namespace

bool glob_match(const std::string &pat, const std::string &name) {
    std::vector<GlobTok> toks = tokenize(pat);
    std::size_t n = name.size();
    std::vector<bool> dp(n + 1, false);
    dp[0] = true;

    for (const GlobTok &t : toks) {
        std::vector<bool> nxt(n + 1, false);
        if (t.kind == GlobTok::Star) {
            bool any = false;
            for (std::size_t j = 0; j <= n; j++) {
                any = any || dp[j];
                nxt[j] = any;
            }
        } else {
            for (std::size_t j = 1; j <= n; j++)
                nxt[j] = dp[j - 1] && tok_matches(t, name[j - 1]);
        }
        dp.swap(nxt);
    }
    return dp[n];
}