#include "lexer.h"
#include <stdexcept>
#include <cctype>
#include <iostream>

static bool is_operator_char(char c) {
    return c == '|' || c == '&' || c == ';' || c == '<' || c == '>';
}

static bool is_number(const std::string &word) {
    if(word.empty()) return false;
    for(char c : word)
        if(!std::isdigit((unsigned char)c))
            return false;
    return true;
}
std::vector<Token> lex(const std::string &line) {
    std::vector<Token> tokens;
    std::size_t i = 0;
    int pending_fd = -1;
    while(i < line.size()) {
        char c = line[i];
        if(c == ' ' || c == '\t') {
            i++;
            continue;
        }
        if(c == '|') {
            if(i + 1 < line.size() && line[i + 1] == '|') {
                tokens.push_back({TokenType::OrIf, "||"});
                i += 2;
            }
            else {
                tokens.push_back({TokenType::Pipe, "|"});
                i++;
            }
        }
        else if(c == '&') {
            if(i + 1 < line.size() && line[i + 1] == '&') {
                tokens.push_back({TokenType::AndIf, "&&"});
                i += 2;
            }
            else if(i + 1 < line.size() && line[i + 1] == '>') {
                tokens.push_back({TokenType::AndGreat, "&>"});
                i += 2;
            }
            else {
                tokens.push_back({TokenType::Amp, "&"});
                i++;
            }
        }
        else if(c == ';') {
            tokens.push_back({TokenType::Semi, ";"});
            i++;
        }
        else if(c == '<') {
            if(i + 1 < line.size() && line[i + 1] == '&') {
                tokens.push_back({TokenType::LessAnd, "<&", pending_fd});
                i += 2;
            }
            else {
                tokens.push_back({TokenType::Less, "<", pending_fd});
                i++;
            }
            pending_fd = -1;
        }
        else if(c == '>') {
            if(i + 1 < line.size() && line[i + 1] == '>') {
                tokens.push_back({TokenType::DGreat, ">>", pending_fd});
                i += 2;
            }
            else if(i + 1 < line.size() && line[i + 1] == '&') {
                tokens.push_back({TokenType::GreatAnd, ">&", pending_fd});
                i += 2;
            } 
            else {
                tokens.push_back({TokenType::Great, ">", pending_fd});
                i++;
            }
            pending_fd = -1;
        }
        else {
            std::string word = "";
            while(i < line.size()) {
                char ch = line[i];
                if(ch == ' ' || ch == '\t' || is_operator_char(ch)) break;
                if(ch == '\'') {
                    std::size_t close = line.find('\'', i + 1);
                    if(close == std::string::npos) {
                        throw std::runtime_error("syntax error: unclosed quote");
                    }
                    word += line.substr(i, close - i + 1);
                    i = close + 1;
                }
                else if(ch == '"') {
                    std::size_t j = i + 1;
                    while(j < line.size() && line[j] != '"') {
                        if(line[j] == '\\') j += 2;
                        else j++;
                    }
                    if(j >= line.size()) {
                        throw std::runtime_error("syntax error: unclosed quote");
                    }
                    word += line.substr(i, j - i + 1);
                    i = j + 1;
                }
                else if(ch == '\\') {
                    if(i + 1 == line.size()) {
                        throw std::runtime_error("syntax error: backslash at end of line");
                    }
                    word += line.substr(i, 2);
                    i += 2;
                }
                else {
                    word += ch;
                    i++;
                }
            }
            if(word.size() <= 3 && is_number(word)) {
                if(i < line.size() && (line[i] == '<' || line[i] == '>')) {
                    pending_fd = std::stoi(word);
                    continue;
                }
            }
            tokens.push_back({TokenType::Word, word});
        }
    }
    return tokens;
}

const char *token_name(TokenType type) {
    switch(type) {
        case TokenType::Word:     return "WORD";
        case TokenType::Pipe:     return "PIPE";
        case TokenType::OrIf:     return "ORIF";
        case TokenType::Amp:      return "AMP";
        case TokenType::AndIf:    return "ANDIF";
        case TokenType::Semi:     return "SEMI";
        case TokenType::Less:     return "LESS";
        case TokenType::Great:    return "GREAT";
        case TokenType::DGreat:   return "DGREAT";
        case TokenType::GreatAnd: return "GREATAND";
        case TokenType::LessAnd:  return "LESSAND";
        case TokenType::AndGreat: return "ANDGREAT";
    }
    return "?";
}