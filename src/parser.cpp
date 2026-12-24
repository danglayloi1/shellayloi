#include "parser.h"
#include <stdexcept>

static int default_fd(TokenType op) {
    return (op == TokenType::Less || op == TokenType::LessAnd) ? 0 : 1;
}

namespace {
    struct Parser {
        const std::vector<Token> &toks;
        std::size_t pos = 0;

        bool at_end() const {
            return pos >= toks.size();
        }
        const Token &peek() const {
            return toks[pos];
        }

        [[noreturn]] void error() const {
            std::string near = at_end() ? "newline" : peek().text;
            throw std::runtime_error("syntax error near unexpected token '" + near + "'");
        }
        static bool is_redirect(TokenType t) {
            return t == TokenType::Less || t == TokenType::Great || t == TokenType::DGreat
                || t == TokenType::LessAnd || t == TokenType::GreatAnd || t == TokenType::AndGreat;
        }

        Command parse_command() {
            Command cmd;
            while(!at_end()) {
                const Token &t = peek();
                if(t.type == TokenType::Word) {
                    cmd.words.push_back(t.text);
                    pos++;
                }
                else if(is_redirect(t.type)) {
                    pos++;
                    if(at_end() || peek().type != TokenType::Word) error();
                    int fd = (t.fd != -1) ? t.fd : default_fd(t.type);
                    cmd.redirects.push_back({t.type, fd, peek().text});
                    pos++;
                }
                else break;

            }
            if(cmd.words.empty() && cmd.redirects.empty()) error();
            return cmd;
        }
        Pipeline parse_pipeline() {
            Pipeline pl;
            pl.commands.push_back(parse_command());
            while(!at_end() && peek().type == TokenType::Pipe) {
                pos++;
                pl.commands.push_back(parse_command());
            }
            return pl;
        }
        AndOr parse_and_or() {
            AndOr ao;
            ao.pipelines.push_back(parse_pipeline());
            while(!at_end() && (peek().type == TokenType::AndIf || peek().type == TokenType::OrIf)) {
                ao.ops.push_back(peek().type);
                pos++;
                ao.pipelines.push_back(parse_pipeline());
            }
            return ao;
        }
        List parse_list() {
            List list;
            while(!at_end()) {
                ListItem item;
                item.and_or = parse_and_or();
                if(at_end()) {
                    list.items.push_back(item);
                    break;
                }
                if(peek().type == TokenType::Semi || peek().type == TokenType::Amp) {
                    item.background = (peek().type == TokenType::Amp);
                    pos++;
                    list.items.push_back(item);
                    if(at_end()) break;
                    continue;
                }
                error();
            }
            return list;
        }
    };
}

List parse(const std::vector<Token> &tokens) {
    Parser p{tokens};
    return p.parse_list();
}

static const char *redir_symbol(TokenType t) {
    switch(t) {
        case TokenType::Less: return "<";
        case TokenType::Great: return ">";
        case TokenType::DGreat: return ">>";
        case TokenType::LessAnd:  return "<&";
        case TokenType::GreatAnd: return ">&";
        case TokenType::AndGreat: return "&>";
        default: return "?";
    }
}
static std::string dump_command(const Command &cmd) {
    std::string s = "[";
    for(std::size_t i = 0; i < cmd.words.size(); i++) {
        if(i > 0) s += " ";
        s += cmd.words[i];
    }
    for(const Redirect &r : cmd.redirects) {
        if(s.size() > 1) s += " ";
        if(r.fd != default_fd(r.op)) s += std::to_string(r.fd);
        s += redir_symbol(r.op);
        s += r.target;
    }
    return s + "]";
}
static std::string dump_pipeline(const Pipeline &pl) {
    std::string s = dump_command(pl.commands[0]);
    for(std::size_t i = 1; i < pl.commands.size(); i++) {
        s += " | ";
        s += dump_command(pl.commands[i]);
    }
    return s;
}
static std::string dump_and_or(const AndOr &ao) {
    std::string s = dump_pipeline(ao.pipelines[0]);
    for(std::size_t i = 1; i < ao.pipelines.size(); i++) {
        s += (ao.ops[i - 1] == TokenType::AndIf) ? " && " : " || ";
        s += dump_pipeline(ao.pipelines[i]);
    }
    return s;
}
std::string dump(const List &list) {
    std::string s = "";
    for(std::size_t i = 0; i < list.items.size(); i++) {
        if(i > 0) s += " ";
        s += dump_and_or(list.items[i].and_or);
        s += (list.items[i].background) ? " &" : " ;";
    }
    return s;
}