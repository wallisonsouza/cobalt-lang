#pragma once
#include "types.hpp"
#include <algorithm>

namespace cobalt {
class Checker {
    const Program& program_;
    std::unordered_map<std::string,const Function*> functions_;
    std::unordered_map<std::string,const StructDecl*> structs_;
    std::unordered_map<std::string,std::pair<const EnumDecl*,const EnumVariant*>> variants_;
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
        if(auto*n=dynamic_cast<const Name*>(&e)) {
            auto variant=variants_.find(n->value);
            if(variant!=variants_.end()) {
                if(!variant->second.second->payloadTypes.empty()) throw Error("type: enum variant "+n->value+" requires payload arguments");
                return variant->second.first->name;
            }
            return lookup(n->value).first;
        }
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
                auto variant=variants_.find(n->value);
                if(variant!=variants_.end()) {
                    const auto& expected=variant->second.second->payloadTypes;
                    if(c->args.size()!=expected.size()) throw Error("type: wrong payload count for enum variant "+n->value);
                    for(size_t i=0;i<expected.size();++i) require(checkExpr(*c->args[i]),expected[i],"invalid payload type for "+n->value);
                    return variant->second.first->name;
                }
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
            std::unordered_map<std::string,bool> covered;
            auto enumIt=std::find_if(program_.enums.begin(),program_.enums.end(),[&](const EnumDecl& e){return e.name==valueType;});
            for(const auto& arm:m->arms) {
                if(arm.pattern=="_") {
                    if(hasDefault) throw Error("type: duplicate default match arm");
                    hasDefault=true;
                    if(!arm.binding.empty()) throw Error("type: wildcard pattern cannot bind a value");
                } else if(enumIt!=program_.enums.end()) {
                    auto variant=variants_.find(arm.pattern);
                    if(variant==variants_.end() || variant->second.first->name!=valueType)
                        throw Error("type: unknown variant "+arm.pattern+" for "+valueType);
                    if(covered[arm.pattern]) throw Error("type: duplicate match variant "+arm.pattern);
                    covered[arm.pattern]=true;
                    const auto& payload=variant->second.second->payloadTypes;
                    if(payload.empty()&&!arm.binding.empty()) throw Error("type: unit variant "+arm.pattern+" has no payload");
                    if(!payload.empty()&&arm.binding.empty()) throw Error("type: variant "+arm.pattern+" requires a payload binding");
                    scopes_.emplace_back();
                    if(!arm.binding.empty()) scopes_.back()[arm.binding]={payload.front(),false};
                    checkStmt(*arm.body);
                    scopes_.pop_back();
                    continue;
                } else {
                    if(!arm.binding.empty()) throw Error("type: payload bindings require an enum value");
                    std::string patternType=arm.patternKind==K::True||arm.patternKind==K::False?"bool":
                        arm.patternKind==K::Str?"str":"i64";
                    require(patternType,valueType,"match pattern type does not match value type");
                }
                checkStmt(*arm.body);
            }
            if(m->arms.empty()) throw Error("type: match requires at least one arm");
            if(enumIt!=program_.enums.end()&&!hasDefault) {
                for(const auto& variant:enumIt->variants) if(!covered[variant.name])
                    throw Error("type: non-exhaustive match; missing "+variant.name);
            }
            return;
        }
    }
public:
    explicit Checker(const Program& p):program_(p) {
        for(const auto& e:p.enums) {
            if(structs_.contains(e.name) || std::any_of(p.structs.begin(),p.structs.end(),[&](const StructDecl& s){return s.name==e.name;}))
                throw Error("type: duplicate type name "+e.name);
            if(std::any_of(p.enums.begin(),p.enums.end(),[&](const EnumDecl& other){return &other!=&e && other.name==e.name;}))
                throw Error("type: duplicate enum "+e.name);
            if(e.variants.empty()) throw Error("type: enum "+e.name+" must declare at least one variant");
            for(const auto& v:e.variants) {
                if(variants_.contains(v.name)) throw Error("type: duplicate enum variant "+v.name);
                if(v.payloadTypes.size()>1) throw Error("type: this Cobalt milestone supports one payload per enum variant");
                variants_[v.name]={&e,&v};
            }
        }
        for(const auto& s:p.structs) {
            if(structs_.contains(s.name)) throw Error("type: duplicate struct "+s.name);
            structs_[s.name]=&s;
        }
        for(const auto& e:p.enums) for(const auto& variant:e.variants) for(const auto& payloadType:variant.payloadTypes) {
            const bool known=payloadType=="i64"||payloadType=="bool"||payloadType=="str"||
                structs_.contains(payloadType)||std::any_of(p.enums.begin(),p.enums.end(),[&](const EnumDecl& other){return other.name==payloadType;});
            if(!known) throw Error("type: unknown payload type "+payloadType+" in variant "+variant.name);
        }
        for(const auto& s:p.structs) {
            std::unordered_map<std::string,bool> fieldNames;
            for(const auto& f:s.fields) {
                if(fieldNames[f.name]) throw Error("type: duplicate field "+s.name+"."+f.name);
                fieldNames[f.name]=true;
                if(f.typeName!="i64"&&f.typeName!="bool"&&f.typeName!="str"&&!structs_.contains(f.typeName)&&std::none_of(p.enums.begin(),p.enums.end(),[&](const EnumDecl& e){return e.name==f.typeName;}))
                    throw Error("type: unknown field type "+f.typeName);
            }
        }
        for(const auto& f:p.functions) {
            if(f.returnType!="void"&&f.returnType!="i64"&&f.returnType!="bool"&&f.returnType!="str"&&!structs_.contains(f.returnType)&&std::none_of(p.enums.begin(),p.enums.end(),[&](const EnumDecl& e){return e.name==f.returnType;}))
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
                if(p.typeName!="i64"&&p.typeName!="bool"&&p.typeName!="str"&&!structs_.contains(p.typeName)&&std::none_of(program_.enums.begin(),program_.enums.end(),[&](const EnumDecl& e){return e.name==p.typeName;}))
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


} // namespace cobalt
