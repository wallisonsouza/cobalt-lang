#pragma once
#include "ast.hpp"

namespace cobalt {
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
                    if(arm.pattern!="_" && eat(K::Lp)) {
                        arm.binding=need(K::Id,"expected binding name in enum pattern").text;
                        need(K::Rp,"expected ) after enum pattern");
                    }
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
            if (eat(K::Enum)) {
                EnumDecl e; e.name=need(K::Id,"expected enum name").text;
                need(K::Lb,"expected { after enum name");
                while(kind()!=K::Rb && kind()!=K::End) {
                    EnumVariant v; v.name=need(K::Id,"expected enum variant name").text;
                    if(eat(K::Lp)) {
                        v.payloadTypes.push_back(typeName());
                        while(eat(K::Comma)) v.payloadTypes.push_back(typeName());
                        need(K::Rp,"expected ) after enum payload types");
                    }
                    e.variants.push_back(std::move(v));
                    if(!eat(K::Comma) && kind()!=K::Rb) need(K::Semi,"expected , between enum variants");
                }
                need(K::Rb,"expected } after enum"); p.enums.push_back(std::move(e));
            } else if (eat(K::Struct)) {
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


} // namespace cobalt
