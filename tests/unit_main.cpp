#include "lexer.h"
#include "parser.h"
#include <iostream>

int main() {
    struct Case {
        std::string input; std::string expected;
    };
    std::vector<Case> cases = {
        {"ls",                     "[ls] ;"},
        {"ls -l | wc > out",       "[ls -l] | [wc >out] ;"},
        {"a && b || c",            "[a] && [b] || [c] ;"},
        {"echo a; echo b",         "[echo a] ; [echo b] ;"},
        {"sleep 5 &",              "[sleep 5] &"},
        {"echo a; sleep 5 & echo b", "[echo a] ; [sleep 5] & [echo b] ;"},
        {"echo a > f b",           "[echo a b >f] ;"},
        {"sort < in > out",        "[sort <in >out] ;"},
        {"echo \"a b\" > 'f g'",   "[echo \"a b\" >'f g'] ;"},
        {"echo a ; ; echo b",      "ERROR"},
        {"| wc",                   "ERROR"},
        {"ls |",                   "ERROR"},
        {"echo >",                 "ERROR"},
    };
    return 0;
}