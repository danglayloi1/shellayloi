#pragma once
#include <string>
#include <vector>

enum class TokenType {
    Word,
    Pipe,
    OrIf,
    Amp,
    AndIf,
    Semi,
    Less,
    Great,
    DGreat,
    GreatAnd,
    LessAnd,
    AndGreat
};

struct Token {
    TokenType type;
    std::string text;
    int fd = -1;
};

std::vector<Token> lex(const std::string &line);

const char *token_name(TokenType type);