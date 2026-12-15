#pragma once
#include "checker.hpp"
#include <iostream>

namespace cobalt {
class VM {
    std::unordered_map<std::string,const Function*> functions_;
    std::unordered_map<std::string,const StructDecl*> structs_;
    std::unordered_map<std::string,std::pair<const EnumDecl*,const EnumVariant*>> variants_;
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
        if(auto*n=dynamic_cast<const Name*>(&e)) {
            auto variant=variants_.find(n->value);
            if(variant!=variants_.end()) {
                auto object=std::make_shared<Object>(); object->typeName=variant->second.first->name; object->variantName=n->value; return object;
            }
            return lookup(n->value).value;
        }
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
                auto variant=variants_.find(n->value);
                if(variant!=variants_.end()) {
                    auto object=std::make_shared<Object>(); object->typeName=variant->second.first->name; object->variantName=n->value;
                    for(const auto& arg:c->args) object->payload.push_back(eval(*arg));
                    return object;
                }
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
        else { auto o=std::get<std::shared_ptr<Object>>(v); if(!o->variantName.empty()) { std::cout<<o->variantName; if(!o->payload.empty()) std::cout<<"(...)"; } else std::cout<<o->typeName<<"{...}"; }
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
            auto object=std::get_if<std::shared_ptr<Object>>(&value);
            for(const auto& arm:m->arms) {
                if(arm.pattern=="_") { fallback=&arm; continue; }
                if(object && !(*object)->variantName.empty()) {
                    if((*object)->variantName==arm.pattern) {
                        scopes_.emplace_back();
                        if(!arm.binding.empty()) scopes_.back()[arm.binding]={(*object)->payload.at(0),false};
                        try { exec(*arm.body); } catch(...) { scopes_.pop_back(); throw; }
                        scopes_.pop_back(); return;
                    }
                    continue;
                }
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
        for(const auto& e:p.enums) for(const auto& variant:e.variants) variants_[variant.name]={&e,&variant};
    }
    void run() {
        auto it=functions_.find("main"); if(it==functions_.end()) throw Error("runtime: missing fn main");
        invoke(*it->second,{});
    }
};


} // namespace cobalt
