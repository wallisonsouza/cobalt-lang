#pragma once
#include <cctype>
#include <cstdint>
#include <initializer_list>
#include <memory>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <utility>
#include <variant>
#include <vector>

namespace cobalt {
struct Error : std::runtime_error { using std::runtime_error::runtime_error; };
enum class K {
    End, Id, Int, Str,
    Fn, Struct, Enum, Impl, Let, Var, Return, True, False,
    If, Else, While, For, In, Loop, Break, Continue, Match,
    Lp, Rp, Lb, Rb, Colon, Semi, Comma, Dot, DotDot, Arrow, FatArrow,
    Plus, Minus, Star, Slash, Percent, Eq, EqEq, Bang, BangEq,
    Less, Greater, LessEq, GreaterEq, AndAnd, OrOr, Pipe
};

struct Token { K kind; std::string text; int line; };

class Lexer {
    std::string source_;
    size_t pos_ = 0;
    int line_ = 1;

    char peek(size_t offset = 0) const {
        const auto at = pos_ + offset;
        return at < source_.size() ? source_[at] : '\0';
    }
    char take() {
        const char c = peek();
        if (pos_ < source_.size()) ++pos_;
        if (c == '\n') ++line_;
        return c;
    }
    void skipSpace() {
        for (;;) {
            while (peek() == ' ' || peek() == '\t' || peek() == '\r' || peek() == '\n') take();
            if (peek() == '/' && peek(1) == '/') {
                while (peek() && peek() != '\n') take();
                continue;
            }
            break;
        }
    }
public:
    explicit Lexer(std::string source) : source_(std::move(source)) {}

    std::vector<Token> run() {
        std::vector<Token> out;
        for (;;) {
            skipSpace();
            const int line = line_;
            const char c = take();
            if (!c) { out.push_back({K::End, "", line}); break; }

            if (std::isalpha(static_cast<unsigned char>(c)) || c == '_') {
                std::string word(1, c);
                while (std::isalnum(static_cast<unsigned char>(peek())) || peek() == '_') word += take();
                static const std::unordered_map<std::string, K> keywords{
                    {"fn",K::Fn},{"struct",K::Struct},{"enum",K::Enum},{"impl",K::Impl},
                    {"let",K::Let},{"var",K::Var},{"return",K::Return},
                    {"true",K::True},{"false",K::False},{"if",K::If},
                    {"else",K::Else},{"while",K::While},{"for",K::For},
                    {"in",K::In},{"loop",K::Loop},{"break",K::Break},
                    {"continue",K::Continue},{"match",K::Match}
                };
                auto it = keywords.find(word);
                out.push_back({it == keywords.end() ? K::Id : it->second, word, line});
                continue;
            }
            if (std::isdigit(static_cast<unsigned char>(c))) {
                std::string number(1, c);
                while (std::isdigit(static_cast<unsigned char>(peek()))) number += take();
                out.push_back({K::Int, number, line});
                continue;
            }
            if (c == '"') {
                std::string value;
                while (peek() && peek() != '"') {
                    char x = take();
                    if (x == '\\') {
                        const char escaped = take();
                        if (!escaped) throw Error("lexer: unfinished escape at line " + std::to_string(line));
                        switch (escaped) {
                            case 'n': value += '\n'; break;
                            case 't': value += '\t'; break;
                            case '"': value += '"'; break;
                            case '\\': value += '\\'; break;
                            default: throw Error("lexer: unknown escape at line " + std::to_string(line));
                        }
                    } else value += x;
                }
                if (take() != '"') throw Error("lexer: unterminated string at line " + std::to_string(line));
                out.push_back({K::Str, value, line});
                continue;
            }

            auto one = [&](K kind) { out.push_back({kind, std::string(1, c), line}); };
            switch (c) {
                case '(': one(K::Lp); break; case ')': one(K::Rp); break;
                case '{': one(K::Lb); break; case '}': one(K::Rb); break;
                case ':': one(K::Colon); break; case ';': one(K::Semi); break;
                case ',': one(K::Comma); break; case '+': one(K::Plus); break;
                case '*': one(K::Star); break; case '/': one(K::Slash); break;
                case '%': one(K::Percent); break;
                case '.': if (peek()=='.') { take(); out.push_back({K::DotDot,"..",line}); } else one(K::Dot); break;
                case '-': if (peek()=='>') { take(); out.push_back({K::Arrow,"->",line}); } else one(K::Minus); break;
                case '=': if (peek()=='=') { take(); out.push_back({K::EqEq,"==",line}); } else if (peek()=='>') { take(); out.push_back({K::FatArrow,"=>",line}); } else one(K::Eq); break;
                case '!': if (peek()=='=') { take(); out.push_back({K::BangEq,"!=",line}); } else one(K::Bang); break;
                case '<': if (peek()=='=') { take(); out.push_back({K::LessEq,"<=",line}); } else one(K::Less); break;
                case '>': if (peek()=='=') { take(); out.push_back({K::GreaterEq,">=",line}); } else one(K::Greater); break;
                case '&': if (peek()=='&') { take(); out.push_back({K::AndAnd,"&&",line}); } else throw Error("lexer: expected && at line "+std::to_string(line)); break;
                case '|': if (peek()=='|') { take(); out.push_back({K::OrOr,"||",line}); } else one(K::Pipe); break;
                default: throw Error("lexer: invalid character at line " + std::to_string(line));
            }
        }
        return out;
    }
};


} // namespace cobalt
