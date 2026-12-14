#include <initializer_list>
#include <cctype>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <iterator>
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
    Fn, Struct, Impl, Let, Var, Return, True, False,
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
                    {"fn",K::Fn},{"struct",K::Struct},{"impl",K::Impl},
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

using Value = std::variant<int64_t, bool, std::string, std::shared_ptr<struct Object>>;
struct Expr { virtual ~Expr() = default; };
using E = std::unique_ptr<Expr>;
struct Literal : Expr { Value value; explicit Literal(Value v):value(std::move(v)){} };
struct Name : Expr { std::string value; explicit Name(std::string n):value(std::move(n)){} };
struct Unary : Expr { K op; E rhs; Unary(K o,E e):op(o),rhs(std::move(e)){} };
struct Binary : Expr { E lhs,rhs; K op; Binary(E a,K o,E b):lhs(std::move(a)),rhs(std::move(b)),op(o){} };
struct Member : Expr { E object; std::string field; Member(E o,std::string f):object(std::move(o)),field(std::move(f)){} };
struct Call : Expr { E callee; std::vector<E> args; };
struct FieldInit { std::string name; E value; };
struct StructInit : Expr { std::string typeName; std::vector<FieldInit> fields; };

struct Stmt { virtual ~Stmt() = default; };
using S = std::unique_ptr<Stmt>;
struct Block : Stmt { std::vector<S> statements; };
struct Decl : Stmt { std::string name,typeName; bool mutableValue=false; E init; };
struct Assign : Stmt { E target,value; };
struct Return : Stmt { E value; };
struct ExprStmt : Stmt { E value; };
struct If : Stmt { E condition; S thenBranch,elseBranch; };
struct While : Stmt { E condition; S body; };
struct For : Stmt { std::string name; E first,last; S body; };
struct Loop : Stmt { S body; };
struct Break : Stmt {};
struct Continue : Stmt {};
struct MatchArm { std::string pattern; K patternKind=K::Id; S body; };
struct Match : Stmt { E value; std::vector<MatchArm> arms; };

struct Param { std::string name,typeName; };
struct Function { std::string name,returnType="void",owner; std::vector<Param> params; std::unique_ptr<Block> body; };
struct Field { std::string name,typeName; };
struct StructDecl { std::string name; std::vector<Field> fields; };
struct Program { std::vector<StructDecl> structs; std::vector<Function> functions; };

class Parser {
    std::vector<Token> tokens_;
    size_t pos_=0;
    K kind() const { return tokens_[pos_].kind; }
    const Token& current() const { return tokens_[pos_]; }
    bool eat(K k) { if (kind()!=k) return false; ++pos_; return true; }
    Token need(K k,const std::string& message) {
        if (kind()!=k) throw Error("parser: "+message+" at line "+std::to_string(current().line));
        return tokens_[pos_++];
    }
    std::string typeName() { return need(K::Id,"expected type name").text; }

    E primary() {
        if (eat(K::Int)) {
            try { return std::make_unique<Literal>(static_cast<int64_t>(std::stoll(tokens_[pos_-1].text))); }
            catch (...) { throw Error("parser: integer literal is out of range"); }
        }
        if (eat(K::Str)) return std::make_unique<Literal>(tokens_[pos_-1].text);
        if (eat(K::True)) return std::make_unique<Literal>(true);
        if (eat(K::False)) return std::make_unique<Literal>(false);
        if (eat(K::Minus) || eat(K::Bang)) {
            const K op=tokens_[pos_-1].kind;
            return std::make_unique<Unary>(op,primary());
        }
        if (eat(K::Lp)) { auto e=expression(); need(K::Rp,"expected )"); return e; }
        if (eat(K::Id)) {
            const std::string name=tokens_[pos_-1].text;
            if (eat(K::Lb)) {
                auto init=std::make_unique<StructInit>(); init->typeName=name;
                if (kind()!=K::Rb) {
                    do {
                        FieldInit f; f.name=need(K::Id,"expected field name").text;
                        need(K::Colon,"expected : after field name"); f.value=expression();
                        init->fields.push_back(std::move(f));
                    } while (eat(K::Comma));
                }
                need(K::Rb,"expected } after struct initializer");
                return init;
            }
            return std::make_unique<Name>(name);
        }
        throw Error("parser: expected expression at line "+std::to_string(current().line));
    }

    E postfix() {
        auto value=primary();
        for (;;) {
            if (eat(K::Dot)) {
                auto field=need(K::Id,"expected member name").text;
                value=std::make_unique<Member>(std::move(value),std::move(field));
            } else if (eat(K::Lp)) {
                auto call=std::make_unique<Call>(); call->callee=std::move(value);
                if (kind()!=K::Rp) { do { call->args.push_back(expression()); } while (eat(K::Comma)); }
                need(K::Rp,"expected ) after arguments");
                value=std::move(call);
            } else break;
        }
        return value;
    }
    E unary() {
        if (eat(K::Minus)) return std::make_unique<Unary>(K::Minus,unary());
        if (eat(K::Bang)) return std::make_unique<Unary>(K::Bang,unary());
        return postfix();
    }
    E binaryLevel(E (Parser::*next)(),std::initializer_list<K> ops) {
        auto lhs=(this->*next)();
        for (;;) {
            K op=kind(); bool found=false; for (K candidate:ops) if (candidate==op) found=true;
            if (!found) break;
            ++pos_; lhs=std::make_unique<Binary>(std::move(lhs),op,(this->*next)());
        }
        return lhs;
    }
    E factor(){return binaryLevel(&Parser::unary,{K::Star,K::Slash,K::Percent});}
    E term(){return binaryLevel(&Parser::factor,{K::Plus,K::Minus});}
    E comparison(){return binaryLevel(&Parser::term,{K::Less,K::Greater,K::LessEq,K::GreaterEq});}
    E equality(){return binaryLevel(&Parser::comparison,{K::EqEq,K::BangEq});}
    E logicalAnd(){return binaryLevel(&Parser::equality,{K::AndAnd});}
    E expression(){return binaryLevel(&Parser::logicalAnd,{K::OrOr});}

    std::unique_ptr<Block> block() {
        need(K::Lb,"expected {");
        auto b=std::make_unique<Block>();
        while (kind()!=K::Rb && kind()!=K::End) b->statements.push_back(statement());
        need(K::Rb,"expected }");
        return b;
    }
    S statement() {
        if (kind()==K::Lb) return block();
        if (eat(K::Let) || eat(K::Var)) {
            auto d=std::make_unique<Decl>(); d->mutableValue=tokens_[pos_-1].kind==K::Var;
            d->name=need(K::Id,"expected variable name").text;
            if (eat(K::Colon)) d->typeName=typeName();
            need(K::Eq,"expected = in variable declaration"); d->init=expression();
            need(K::Semi,"expected ; after declaration"); return d;
        }
        if (eat(K::Return)) {
            auto r=std::make_unique<Return>(); if (kind()!=K::Semi) r->value=expression();
            need(K::Semi,"expected ; after return"); return r;
        }
        if (eat(K::If)) {
            auto s=std::make_unique<If>(); need(K::Lp,"expected ( after if");
            s->condition=expression(); need(K::Rp,"expected ) after condition");
            s->thenBranch=block(); if (eat(K::Else)) {
                if (kind()==K::If) s->elseBranch=statement(); else s->elseBranch=block();
            }
            return s;
        }
        if (eat(K::While)) {
            auto s=std::make_unique<While>(); need(K::Lp,"expected ( after while");
            s->condition=expression(); need(K::Rp,"expected ) after condition");
            s->body=block(); return s;
        }
        if (eat(K::For)) {
            auto s=std::make_unique<For>(); s->name=need(K::Id,"expected loop variable").text;
            need(K::In,"expected in after loop variable"); s->first=expression();
            need(K::DotDot,"expected .. in range"); s->last=expression(); s->body=block(); return s;
        }
        if (eat(K::Loop)) { auto s=std::make_unique<Loop>(); s->body=block(); return s; }
        if (eat(K::Break)) { need(K::Semi,"expected ; after break"); return std::make_unique<Break>(); }
        if (eat(K::Continue)) { need(K::Semi,"expected ; after continue"); return std::make_unique<Continue>(); }
        if (eat(K::Match)) {
            auto m=std::make_unique<Match>(); need(K::Lp,"expected ( after match");
            m->value=expression(); need(K::Rp,"expected ) after match value"); need(K::Lb,"expected { after match");
            while (kind()!=K::Rb && kind()!=K::End) {
                MatchArm arm;
                if (kind()==K::Int||kind()==K::Str||kind()==K::True||kind()==K::False) {
                    arm.patternKind=kind(); arm.pattern=tokens_[pos_++].text;
                } else {
                    arm.patternKind=K::Id; arm.pattern=need(K::Id,"expected match pattern").text;
                    if(arm.pattern!="_") throw Error("parser: only _ is supported as an identifier pattern");
                }
                need(K::FatArrow,"expected => after pattern"); arm.body=block();
                m->arms.push_back(std::move(arm)); eat(K::Comma);
            }
            need(K::Rb,"expected } after match"); return m;
        }

        auto lhs=expression();
        if (eat(K::Eq)) {
            auto a=std::make_unique<Assign>(); a->target=std::move(lhs); a->value=expression();
            need(K::Semi,"expected ; after assignment"); return a;
        }
        need(K::Semi,"expected ; after expression"); auto e=std::make_unique<ExprStmt>(); e->value=std::move(lhs); return e;
    }

    Function function(std::string owner={}) {
        need(K::Fn,"expected fn"); Function f; f.owner=std::move(owner);
        f.name=need(K::Id,"expected function name").text; need(K::Lp,"expected (");
        if (kind()!=K::Rp) {
            do {
                Param p; p.name=need(K::Id,"expected parameter name").text;
                if (p.name=="self" && kind()!=K::Colon) p.typeName=f.owner;
                else { need(K::Colon,"expected : after parameter"); p.typeName=typeName(); }
                f.params.push_back(std::move(p));
            } while (eat(K::Comma));
        }
        need(K::Rp,"expected )");
        if (eat(K::Arrow)) f.returnType=typeName();
        f.body=block(); return f;
    }
public:
    explicit Parser(std::vector<Token> tokens):tokens_(std::move(tokens)){}
    Program run() {
        Program p;
        while (kind()!=K::End) {
            if (eat(K::Struct)) {
                StructDecl s; s.name=need(K::Id,"expected struct name").text; need(K::Lb,"expected { after struct name");
                while (kind()!=K::Rb && kind()!=K::End) {
                    Field f; f.name=need(K::Id,"expected field name").text; need(K::Colon,"expected : after field");
                    f.typeName=typeName(); s.fields.push_back(std::move(f)); eat(K::Comma); eat(K::Semi);
                }
                need(K::Rb,"expected } after struct"); p.structs.push_back(std::move(s));
            } else if (eat(K::Impl)) {
                const auto owner=need(K::Id,"expected type name after impl").text; need(K::Lb,"expected { after impl type");
                while (kind()!=K::Rb && kind()!=K::End) p.functions.push_back(function(owner));
                need(K::Rb,"expected } after impl");
            } else if (kind()==K::Fn) p.functions.push_back(function());
            else throw Error("parser: expected fn, struct or impl at line "+std::to_string(current().line));
        }
        return p;
    }
};

using Fields = std::unordered_map<std::string,Value>;
struct Object { std::string typeName; Fields fields; };
std::string typeOf(const Value& v) {
    if (std::holds_alternative<int64_t>(v)) return "i64";
    if (std::holds_alternative<bool>(v)) return "bool";
    if (std::holds_alternative<std::string>(v)) return "str";
    return std::get<std::shared_ptr<Object>>(v)->typeName;
}
using Scope = std::unordered_map<std::string,std::pair<std::string,bool>>;

class Checker {
    const Program& program_;
    std::unordered_map<std::string,const Function*> functions_;
    std::unordered_map<std::string,const StructDecl*> structs_;
    std::vector<Scope> scopes_;
    std::string returnType_;
    int loopDepth_=0;

    void require(const std::string& actual,const std::string& expected,const std::string& where="") {
        if (actual!=expected) throw Error("type: "+(where.empty()?std::string("expected ")+expected+", got "+actual:where));
    }
    std::pair<std::string,bool> lookup(const std::string& name) {
        for (auto it=scopes_.rbegin();it!=scopes_.rend();++it) {
            auto found=it->find(name); if(found!=it->end()) return found->second;
        }
        throw Error("type: unknown variable "+name);
    }
    std::string memberType(const Expr& object,const std::string& field) {
        const auto objectType=checkExpr(object);
        auto st=structs_.find(objectType);
        if(st==structs_.end()) throw Error("type: "+objectType+" is not a struct");
        for(const auto& f:st->second->fields) if(f.name==field) return f.typeName;
        throw Error("type: "+objectType+" has no field "+field);
    }
    std::string checkExpr(const Expr& e) {
        if(auto*l=dynamic_cast<const Literal*>(&e)) return std::holds_alternative<int64_t>(l->value)?"i64":std::holds_alternative<bool>(l->value)?"bool":"str";
        if(auto*n=dynamic_cast<const Name*>(&e)) return lookup(n->value).first;
        if(auto*u=dynamic_cast<const Unary*>(&e)) {
            auto t=checkExpr(*u->rhs);
            if(u->op==K::Minus) { require(t,"i64","unary - requires i64"); return "i64"; }
            require(t,"bool","! requires bool"); return "bool";
        }
        if(auto*b=dynamic_cast<const Binary*>(&e)) {
            auto a=checkExpr(*b->lhs);
            if(b->op==K::AndAnd||b->op==K::OrOr) { require(a,"bool"); require(checkExpr(*b->rhs),"bool"); return "bool"; }
            auto c=checkExpr(*b->rhs); require(a,c);
            switch(b->op) {
                case K::Plus: case K::Minus: case K::Star: case K::Slash: case K::Percent:
                    require(a,"i64","arithmetic operators require i64"); return "i64";
                case K::Less: case K::Greater: case K::LessEq: case K::GreaterEq:
                    require(a,"i64","ordering comparisons require i64"); return "bool";
                case K::EqEq: case K::BangEq: return "bool";
                default: break;
            }
        }
        if(auto*m=dynamic_cast<const Member*>(&e)) return memberType(*m->object,m->field);
        if(auto*s=dynamic_cast<const StructInit*>(&e)) {
            auto it=structs_.find(s->typeName); if(it==structs_.end()) throw Error("type: unknown struct "+s->typeName);
            std::unordered_map<std::string,bool> seen;
            for(const auto& init:s->fields) {
                if(seen[init.name]) throw Error("type: duplicate field "+init.name);
                seen[init.name]=true;
                bool found=false;
                for(const auto& field:it->second->fields) if(field.name==init.name) {
                    require(checkExpr(*init.value),field.typeName,"invalid type for field "+init.name); found=true; break;
                }
                if(!found) throw Error("type: "+s->typeName+" has no field "+init.name);
            }
            for(const auto& field:it->second->fields) if(!seen[field.name]) throw Error("type: missing field "+field.name+" in "+s->typeName);
            return s->typeName;
        }
        if(auto*c=dynamic_cast<const Call*>(&e)) {
            if(auto*n=dynamic_cast<const Name*>(c->callee.get())) {
                if(n->value=="print") {
                    if(c->args.size()!=1) throw Error("type: print expects exactly one argument");
                    checkExpr(*c->args[0]); return "void";
                }
                auto f=functions_.find(n->value);
                if(f==functions_.end()||!f->second->owner.empty()) throw Error("type: unknown function "+n->value);
                checkArguments(*f->second,c->args); return f->second->returnType;
            }
            if(auto*m=dynamic_cast<const Member*>(c->callee.get())) {
                auto owner=checkExpr(*m->object);
                auto f=functions_.find(owner+"::"+m->field);
                if(f==functions_.end()) throw Error("type: unknown method "+owner+"."+m->field);
                if(f->second->params.empty()||f->second->params[0].name!="self") throw Error("type: method must declare self as its first parameter");
                if(c->args.size()+1!=f->second->params.size()) throw Error("type: wrong argument count for method "+m->field);
                for(size_t i=0;i<c->args.size();++i) require(checkExpr(*c->args[i]),f->second->params[i+1].typeName);
                return f->second->returnType;
            }
            throw Error("type: invalid call target");
        }
        throw Error("type: unsupported expression");
    }
    void checkArguments(const Function& f,const std::vector<E>& args) {
        if(args.size()!=f.params.size()) throw Error("type: wrong argument count for "+f.name);
        for(size_t i=0;i<args.size();++i) require(checkExpr(*args[i]),f.params[i].typeName);
    }
    void checkBlock(const Block& b) {
        scopes_.emplace_back();
        for(const auto& s:b.statements) checkStmt(*s);
        scopes_.pop_back();
    }
    void checkStmt(const Stmt& s) {
        if(auto*b=dynamic_cast<const Block*>(&s)) { checkBlock(*b); return; }
        if(auto*d=dynamic_cast<const Decl*>(&s)) {
            if(scopes_.back().contains(d->name)) throw Error("type: duplicate variable "+d->name);
            auto inferred=checkExpr(*d->init);
            if(!d->typeName.empty()) require(inferred,d->typeName,"initializer of "+d->name+" must be "+d->typeName);
            scopes_.back()[d->name]={d->typeName.empty()?inferred:d->typeName,d->mutableValue}; return;
        }
        if(auto*a=dynamic_cast<const Assign*>(&s)) {
            if(auto*n=dynamic_cast<const Name*>(a->target.get())) {
                auto [t,mut]=lookup(n->value); if(!mut) throw Error("type: cannot assign to immutable variable "+n->value);
                require(checkExpr(*a->value),t); return;
            }
            if(auto*m=dynamic_cast<const Member*>(a->target.get())) {
                auto t=memberType(*m->object,m->field); require(checkExpr(*a->value),t); return;
            }
            throw Error("type: invalid assignment target");
        }
        if(auto*r=dynamic_cast<const Return*>(&s)) { require(r->value?checkExpr(*r->value):"void",returnType_,"return type mismatch"); return; }
        if(auto*e=dynamic_cast<const ExprStmt*>(&s)) { checkExpr(*e->value); return; }
        if(auto*i=dynamic_cast<const If*>(&s)) {
            require(checkExpr(*i->condition),"bool","if condition must be bool");
            checkStmt(*i->thenBranch); if(i->elseBranch) checkStmt(*i->elseBranch); return;
        }
        if(auto*w=dynamic_cast<const While*>(&s)) {
            require(checkExpr(*w->condition),"bool","while condition must be bool");
            ++loopDepth_; checkStmt(*w->body); --loopDepth_; return;
        }
        if(auto*f=dynamic_cast<const For*>(&s)) {
            require(checkExpr(*f->first),"i64","for range start must be i64");
            require(checkExpr(*f->last),"i64","for range end must be i64");
            ++loopDepth_; scopes_.emplace_back(); scopes_.back()[f->name]={"i64",false}; checkStmt(*f->body); scopes_.pop_back(); --loopDepth_; return;
        }
        if(auto*l=dynamic_cast<const Loop*>(&s)) { ++loopDepth_; checkStmt(*l->body); --loopDepth_; return; }
        if(dynamic_cast<const Break*>(&s)||dynamic_cast<const Continue*>(&s)) {
            if(!loopDepth_) throw Error("type: break/continue outside a loop"); return;
        }
        if(auto*m=dynamic_cast<const Match*>(&s)) {
            auto valueType=checkExpr(*m->value); bool hasDefault=false;
            for(const auto& arm:m->arms) {
                if(arm.pattern=="_") { if(hasDefault) throw Error("type: duplicate default match arm"); hasDefault=true; }
                else {
                    std::string patternType=arm.patternKind==K::True||arm.patternKind==K::False?"bool":
                        arm.patternKind==K::Str?"str":"i64";
                    require(patternType,valueType,"match pattern type does not match value type");
                }
                checkStmt(*arm.body);
            }
            if(m->arms.empty()) throw Error("type: match requires at least one arm"); return;
        }
    }
public:
    explicit Checker(const Program& p):program_(p) {
        for(const auto& s:p.structs) {
            if(structs_.contains(s.name)) throw Error("type: duplicate struct "+s.name);
            structs_[s.name]=&s;
        }
        for(const auto& s:p.structs) {
            std::unordered_map<std::string,bool> fieldNames;
            for(const auto& f:s.fields) {
                if(fieldNames[f.name]) throw Error("type: duplicate field "+s.name+"."+f.name);
                fieldNames[f.name]=true;
                if(f.typeName!="i64"&&f.typeName!="bool"&&f.typeName!="str"&&!structs_.contains(f.typeName))
                    throw Error("type: unknown field type "+f.typeName);
            }
        }
        for(const auto& f:p.functions) {
            if(f.returnType!="void"&&f.returnType!="i64"&&f.returnType!="bool"&&f.returnType!="str"&&!structs_.contains(f.returnType))
                throw Error("type: unknown return type "+f.returnType);
            if(!f.owner.empty()&&(f.params.empty()||f.params.front().name!="self"||f.params.front().typeName!=f.owner))
                throw Error("type: method "+f.owner+"."+f.name+" must declare self as its first parameter");
            const auto key=f.owner.empty()?f.name:f.owner+"::"+f.name;
            if(functions_.contains(key)) throw Error("type: duplicate function "+key);
            if(!f.owner.empty()&&!structs_.contains(f.owner)) throw Error("type: impl for unknown struct "+f.owner);
            functions_[key]=&f;
        }
    }
    void run() {
        for(const auto& f:program_.functions) {
            scopes_.clear(); scopes_.emplace_back(); returnType_=f.returnType; loopDepth_=0;
            for(const auto& p:f.params) {
                if(p.typeName!="i64"&&p.typeName!="bool"&&p.typeName!="str"&&!structs_.contains(p.typeName))
                    throw Error("type: unknown parameter type "+p.typeName);
                if(scopes_.back().contains(p.name)) throw Error("type: duplicate parameter "+p.name);
                scopes_.back()[p.name]={p.typeName,false};
            }
            checkBlock(*f.body);
        }
        if(!functions_.contains("main")) throw Error("type: missing fn main");
        if(!functions_.at("main")->params.empty()) throw Error("type: fn main must not take parameters");
    }
};

struct Cell { Value value; bool mutableValue; };
struct ReturnSignal { Value value; };
struct BreakSignal {};
struct ContinueSignal {};

class VM {
    std::unordered_map<std::string,const Function*> functions_;
    std::unordered_map<std::string,const StructDecl*> structs_;
    std::vector<std::unordered_map<std::string,Cell>> scopes_;
    static bool truth(const Value& v) { if(auto*b=std::get_if<bool>(&v)) return *b; throw Error("runtime: expected bool"); }
    Cell& lookup(const std::string& name) {
        for(auto it=scopes_.rbegin();it!=scopes_.rend();++it) {
            auto found=it->find(name); if(found!=it->end()) return found->second;
        }
        throw Error("runtime: unknown variable "+name);
    }
    Value eval(const Expr& e) {
        if(auto*l=dynamic_cast<const Literal*>(&e)) return l->value;
        if(auto*n=dynamic_cast<const Name*>(&e)) return lookup(n->value).value;
        if(auto*u=dynamic_cast<const Unary*>(&e)) {
            auto v=eval(*u->rhs);
            if(u->op==K::Bang) return !truth(v);
            return -std::get<int64_t>(v);
        }
        if(auto*b=dynamic_cast<const Binary*>(&e)) {
            auto a=eval(*b->lhs);
            if(b->op==K::AndAnd&&!truth(a)) return false;
            if(b->op==K::OrOr&&truth(a)) return true;
            auto c=eval(*b->rhs);
            if(b->op==K::AndAnd) return truth(c);
            if(b->op==K::OrOr) return truth(c);
            if(b->op==K::EqEq) return a==c;
            if(b->op==K::BangEq) return a!=c;
            const auto x=std::get<int64_t>(a),y=std::get<int64_t>(c);
            switch(b->op) {
                case K::Plus:return x+y; case K::Minus:return x-y; case K::Star:return x*y;
                case K::Slash:if(!y)throw Error("runtime: division by zero");return x/y;
                case K::Percent:if(!y)throw Error("runtime: division by zero");return x%y;
                case K::Less:return x<y; case K::Greater:return x>y;
                case K::LessEq:return x<=y; case K::GreaterEq:return x>=y;
                default:break;
            }
        }
        if(auto*m=dynamic_cast<const Member*>(&e)) {
            auto object=std::get<std::shared_ptr<Object>>(eval(*m->object));
            auto it=object->fields.find(m->field); if(it==object->fields.end()) throw Error("runtime: unknown field "+m->field);
            return it->second;
        }
        if(auto*s=dynamic_cast<const StructInit*>(&e)) {
            auto object=std::make_shared<Object>(); object->typeName=s->typeName;
            for(const auto& f:s->fields) object->fields[f.name]=eval(*f.value);
            return object;
        }
        if(auto*c=dynamic_cast<const Call*>(&e)) {
            if(auto*n=dynamic_cast<const Name*>(c->callee.get())) {
                if(n->value=="print") { auto v=eval(*c->args.at(0)); print(v); return int64_t(0); }
                std::vector<Value> args; for(const auto& a:c->args) args.push_back(eval(*a));
                return invoke(*functions_.at(n->value),args);
            }
            if(auto*m=dynamic_cast<const Member*>(c->callee.get())) {
                auto receiver=eval(*m->object); auto object=std::get<std::shared_ptr<Object>>(receiver);
                const auto key=object->typeName+"::"+m->field;
                std::vector<Value> args{receiver}; for(const auto& a:c->args) args.push_back(eval(*a));
                return invoke(*functions_.at(key),args);
            }
        }
        throw Error("runtime: invalid expression");
    }
    static void print(const Value& v) {
        if(auto*x=std::get_if<int64_t>(&v)) std::cout<<*x;
        else if(auto*x=std::get_if<bool>(&v)) std::cout<<(*x?"true":"false");
        else if(auto*x=std::get_if<std::string>(&v)) std::cout<<*x;
        else { auto o=std::get<std::shared_ptr<Object>>(v); std::cout<<o->typeName<<"{...}"; }
        std::cout<<'\n';
    }
    void exec(const Stmt& s) {
        if(auto*b=dynamic_cast<const Block*>(&s)) {
            scopes_.emplace_back();
            try { for(const auto& x:b->statements) exec(*x); }
            catch(...) { scopes_.pop_back(); throw; }
            scopes_.pop_back(); return;
        }
        if(auto*d=dynamic_cast<const Decl*>(&s)) { scopes_.back()[d->name]={eval(*d->init),d->mutableValue}; return; }
        if(auto*a=dynamic_cast<const Assign*>(&s)) {
            auto value=eval(*a->value);
            if(auto*n=dynamic_cast<const Name*>(a->target.get())) lookup(n->value).value=value;
            else if(auto*m=dynamic_cast<const Member*>(a->target.get())) {
                auto object=std::get<std::shared_ptr<Object>>(eval(*m->object)); object->fields[m->field]=value;
            }
            return;
        }
        if(auto*r=dynamic_cast<const Return*>(&s)) throw ReturnSignal{r->value?eval(*r->value):Value(int64_t(0))};
        if(auto*e=dynamic_cast<const ExprStmt*>(&s)) { eval(*e->value); return; }
        if(auto*i=dynamic_cast<const If*>(&s)) { if(truth(eval(*i->condition))) exec(*i->thenBranch); else if(i->elseBranch) exec(*i->elseBranch); return; }
        if(auto*w=dynamic_cast<const While*>(&s)) {
            while(truth(eval(*w->condition))) {
                try { exec(*w->body); } catch(const ContinueSignal&) { continue; } catch(const BreakSignal&) { break; }
            } return;
        }
        if(auto*f=dynamic_cast<const For*>(&s)) {
            auto first=std::get<int64_t>(eval(*f->first)),last=std::get<int64_t>(eval(*f->last));
            scopes_.emplace_back();
            try {
                for(auto i=first;i<last;++i) {
                    scopes_.back()[f->name]={i,false};
                    try { exec(*f->body); } catch(const ContinueSignal&) { continue; } catch(const BreakSignal&) { break; }
                }
            } catch(...) { scopes_.pop_back(); throw; }
            scopes_.pop_back(); return;
        }
        if(auto*l=dynamic_cast<const Loop*>(&s)) {
            for(;;) { try { exec(*l->body); } catch(const ContinueSignal&) { continue; } catch(const BreakSignal&) { break; } }
            return;
        }
        if(dynamic_cast<const Break*>(&s)) throw BreakSignal{};
        if(dynamic_cast<const Continue*>(&s)) throw ContinueSignal{};
        if(auto*m=dynamic_cast<const Match*>(&s)) {
            auto value=eval(*m->value); const MatchArm* fallback=nullptr;
            for(const auto& arm:m->arms) {
                if(arm.pattern=="_") { fallback=&arm; continue; }
                Value pattern;
                if(arm.patternKind==K::True) pattern=true;
                else if(arm.patternKind==K::False) pattern=false;
                else if(arm.patternKind==K::Str) pattern=arm.pattern;
                else pattern=static_cast<int64_t>(std::stoll(arm.pattern));
                if(value==pattern) { exec(*arm.body); return; }
            }
            if(fallback) exec(*fallback->body);
        }
    }
    Value invoke(const Function& f,const std::vector<Value>& args) {
        scopes_.emplace_back();
        for(size_t i=0;i<f.params.size();++i) scopes_.back()[f.params[i].name]={args.at(i),false};
        Value result=int64_t(0);
        try { exec(*f.body); }
        catch(const ReturnSignal& signal) { result=signal.value; }
        catch(...) { scopes_.pop_back(); throw; }
        scopes_.pop_back(); return result;
    }
public:
    explicit VM(const Program& p) {
        for(const auto& f:p.functions) functions_[f.owner.empty()?f.name:f.owner+"::"+f.name]=&f;
        for(const auto& s:p.structs) structs_[s.name]=&s;
    }
    void run() {
        auto it=functions_.find("main"); if(it==functions_.end()) throw Error("runtime: missing fn main");
        invoke(*it->second,{});
    }
};

} // namespace cobalt

int main(int argc,char** argv) {
    try {
        if(argc<2 || std::string(argv[1])=="help") {
            std::cout<<"Cobalt 0.2.0\nUsage: cobalt <tokens|check|run> file.co\n"; return 0;
        }
        if(argc<3) throw cobalt::Error("expected a source file");
        std::ifstream input(argv[2]); if(!input) throw cobalt::Error("cannot open source file");
        std::string source((std::istreambuf_iterator<char>(input)),{});
        auto tokens=cobalt::Lexer(source).run();
        const std::string command=argv[1];
        if(command=="tokens") {
            for(const auto& token:tokens) std::cout<<token.line<<" "<<static_cast<int>(token.kind)<<" "<<token.text<<"\n";
            return 0;
        }
        auto program=cobalt::Parser(std::move(tokens)).run();
        cobalt::Checker(program).run();
        if(command=="check") { std::cout<<"OK: no type errors\n"; return 0; }
        if(command=="run") { cobalt::VM(program).run(); return 0; }
        throw cobalt::Error("unknown command: "+command);
    } catch(const std::exception& error) {
        std::cerr<<error.what()<<'\n'; return 1;
    }
}
