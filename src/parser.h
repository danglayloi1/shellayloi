#pragma once
#include "lexer.h"

struct Redirect {
    TokenType op;
    int fd;
    std::string target;
};
struct Command {
    std::vector<std::string> words;
    std::vector<Redirect> redirects;
};
struct Pipeline {
    std::vector<Command> commands;
};
struct AndOr {
    std::vector<Pipeline> pipelines;
    std::vector<TokenType> ops;
};
struct ListItem {
    AndOr and_or;
    bool background = false;
};
struct List {
    std::vector<ListItem> items;
};

List parse(const std::vector<Token> &tokens);
std::string dump(const List &list);