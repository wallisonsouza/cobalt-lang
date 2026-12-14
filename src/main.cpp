#include <cctype>
#include <iterator>
#include <initializer_list>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <variant>
#include <vector>

namespace cobalt {
struct Error : std::runtime_error { using runtime_error::runtime_error; };
enum class K { End, Id, Int, Str, Fn, Let, Var, Return, True, False, Lp, Rp, Lb, Rb, Colon, Semi, Comma, Arrow, Plus, Minus, Star, Slash, Eq, EqEq, BangEq, Less, Greater };
struct Token { K k; std::string s; int line; };
class Lexer {
 std::string src; size_t p=0; int line=1;
 char peek() const { return p<src.size()?src[p]:'\0'; }
 char take(){char c=peek();if(p<src.size())++p;if(c=='\n')++line;return c;}
 void space(){while(peek()==' '||peek()=='\t'||peek()=='\r'||peek()=='\n')take();}
public:
 explicit Lexer(std::string s):src(std::move(s)){}
 std::vector<Token> run(){
  std::vector<Token> out;
  while(true){space();int ln=line;char c=take();if(!c){out.push_back({K::End,"",ln});break;}
   if(c=='/'&&peek()=='/'){while(peek()&&peek()!='\n')take();continue;}
   if(std::isalpha((unsigned char)c)||c=='_'){std::string s(1,c);while(std::isalnum((unsigned char)peek())||peek()=='_')s+=take();K k=K::Id;if(s=="fn")k=K::Fn;else if(s=="let")k=K::Let;else if(s=="var")k=K::Var;else if(s=="return")k=K::Return;else if(s=="true")k=K::True;else if(s=="false")k=K::False;out.push_back({k,s,ln});continue;}
   if(std::isdigit((unsigned char)c)){std::string s(1,c);while(std::isdigit((unsigned char)peek()))s+=take();out.push_back({K::Int,s,ln});continue;}
   if(c=='"'){std::string s;while(peek()&&peek()!='"'){char x=take();if(x=='\\'){char e=take();s+=e=='n'?'\n':e=='t'?'\t':e;}else s+=x;}if(take()!='"')throw Error("lexer: unterminated string");out.push_back({K::Str,s,ln});continue;}
   auto one=[&](K k){out.push_back({k,std::string(1,c),ln});};
   switch(c){case '(':one(K::Lp);break;case ')':one(K::Rp);break;case '{':one(K::Lb);break;case '}':one(K::Rb);break;case ':':one(K::Colon);break;case ';':one(K::Semi);break;case ',':one(K::Comma);break;case '+':one(K::Plus);break;case '*':one(K::Star);break;case '/':one(K::Slash);break;case '-':if(peek()=='>'){take();out.push_back({K::Arrow,"->",ln});}else one(K::Minus);break;case '=':if(peek()=='='){take();out.push_back({K::EqEq,"==",ln});}else one(K::Eq);break;case '!':if(peek()=='='){take();out.push_back({K::BangEq,"!=",ln});}else throw Error("lexer: unexpected !");break;case '<':one(K::Less);break;case '>':one(K::Greater);break;default:throw Error("lexer: invalid character");}
  }return out;
 }
};
using V=std::variant<int64_t,bool,std::string>;
struct Expr {virtual ~Expr()=default;}; using E=std::unique_ptr<Expr>;
struct Lit:Expr{V v;explicit Lit(V x):v(std::move(x)){}};
struct Name:Expr{std::string n;explicit Name(std::string x):n(std::move(x)){}};
struct Bin:Expr{E a,b;K op;Bin(E x,K o,E y):a(std::move(x)),b(std::move(y)),op(o){}};
struct Call:Expr{std::string n;std::vector<E> args;};
struct Stmt{virtual ~Stmt()=default;};using S=std::unique_ptr<Stmt>;
struct Block:Stmt{std::vector<S> body;};
struct Decl:Stmt{std::string n,t;bool mut;E init;};
struct Set:Stmt{std::string n;E v;};
struct Ret:Stmt{E v;};
struct ExprStmt:Stmt{E v;};
struct Param{std::string n,t;};
struct Fn{std::string n,ret="void";std::vector<Param> params;std::unique_ptr<Block> body;};
class Parser{
 std::vector<Token> ts;size_t p=0;
 K k()const{return ts[p].k;}bool eat(K x){if(k()!=x)return false;++p;return true;}
 Token need(K x,const char*m){if(k()!=x)throw Error(std::string("parser: ")+m+" at line "+std::to_string(ts[p].line));return ts[p++];}
 E primary(){if(eat(K::Int))return std::make_unique<Lit>(int64_t(std::stoll(ts[p-1].s)));if(eat(K::Str))return std::make_unique<Lit>(ts[p-1].s);if(eat(K::True))return std::make_unique<Lit>(true);if(eat(K::False))return std::make_unique<Lit>(false);if(eat(K::Id)){auto n=ts[p-1].s;if(eat(K::Lp)){auto c=std::make_unique<Call>();c->n=n;if(k()!=K::Rp){do{c->args.push_back(expr());}while(eat(K::Comma));}need(K::Rp,"expected )");return c;}return std::make_unique<Name>(n);}if(eat(K::Lp)){auto e=expr();need(K::Rp,"expected )");return e;}throw Error("parser: expected expression");}
 E chain(E (Parser::*next)(),std::initializer_list<K> ops){auto e=(this->*next)();while(true){K op=k();bool yes=false;for(auto x:ops)yes|=op==x;if(!yes)break;++p;e=std::make_unique<Bin>(std::move(e),op,(this->*next)());}return e;}
 E mul(){return chain(&Parser::primary,{K::Star,K::Slash});}E expr(){return chain(&Parser::mul,{K::Plus,K::Minus,K::EqEq,K::BangEq,K::Less,K::Greater});}
 S stmt(){if(eat(K::Lb)){auto b=std::make_unique<Block>();while(k()!=K::Rb&&k()!=K::End)b->body.push_back(stmt());need(K::Rb,"expected }");return b;}
  if(eat(K::Let)||eat(K::Var)){bool m=ts[p-1].k==K::Var;auto d=std::make_unique<Decl>();d->mut=m;d->n=need(K::Id,"expected variable").s;if(eat(K::Colon))d->t=need(K::Id,"expected type").s;need(K::Eq,"expected =");d->init=expr();need(K::Semi,"expected ;");return d;}
  if(eat(K::Return)){auto r=std::make_unique<Ret>();if(k()!=K::Semi)r->v=expr();need(K::Semi,"expected ;");return r;}
  if(k()==K::Id&&ts[p+1].k==K::Eq){auto a=std::make_unique<Set>();a->n=ts[p++].s;++p;a->v=expr();need(K::Semi,"expected ;");return a;}
  auto e=std::make_unique<ExprStmt>();e->v=expr();need(K::Semi,"expected ;");return e;
 }
 Fn function(){need(K::Fn,"expected fn");Fn f;f.n=need(K::Id,"expected function name").s;need(K::Lp,"expected (");if(k()!=K::Rp){do{Param a;a.n=need(K::Id,"expected parameter").s;need(K::Colon,"expected :");a.t=need(K::Id,"expected type").s;f.params.push_back(a);}while(eat(K::Comma));}need(K::Rp,"expected )");if(eat(K::Arrow))f.ret=need(K::Id,"expected return type").s;auto b=stmt();auto* raw=dynamic_cast<Block*>(b.release());if(!raw)throw Error("parser: function body must be a block");f.body.reset(raw);return f;}
public:explicit Parser(std::vector<Token>x):ts(std::move(x)){}std::vector<Fn> run(){std::vector<Fn> f;while(k()!=K::End)f.push_back(function());return f;}
};
std::string type(const V&v){if(std::holds_alternative<int64_t>(v))return "i64";if(std::holds_alternative<bool>(v))return "bool";return "str";}
using Scope=std::unordered_map<std::string,std::pair<std::string,bool>>;
class Checker{
 std::unordered_map<std::string,const Fn*> fs;std::vector<Scope> scopes;std::string ret;
 std::string get(const std::string&n){for(auto i=scopes.rbegin();i!=scopes.rend();++i)if(i->contains(n))return i->at(n).first;throw Error("type: unknown name "+n);}
 void require(std::string a,std::string b){if(a!=b)throw Error("type: expected "+b+", got "+a);}
 std::string check(const Expr&e){if(auto*l=dynamic_cast<const Lit*>(&e))return type(l->v);if(auto*n=dynamic_cast<const Name*>(&e))return get(n->n);if(auto*b=dynamic_cast<const Bin*>(&e)){auto a=check(*b->a),c=check(*b->b);require(a,c);if(b->op==K::EqEq||b->op==K::BangEq||b->op==K::Less||b->op==K::Greater)return "bool";if(a=="bool"||a=="str")throw Error("type: invalid arithmetic");return a;}if(auto*c=dynamic_cast<const Call*>(&e)){if(c->n=="print"){if(c->args.size()!=1)throw Error("type: print expects one argument");check(*c->args[0]);return "void";}auto i=fs.find(c->n);if(i==fs.end())throw Error("type: unknown function "+c->n);if(c->args.size()!=i->second->params.size())throw Error("type: wrong argument count");for(size_t n=0;n<c->args.size();++n)require(check(*c->args[n]),i->second->params[n].t);return i->second->ret;}throw Error("type: invalid expression");}
 void stmt(const Stmt&s){if(auto*b=dynamic_cast<const Block*>(&s)){scopes.emplace_back();for(auto&x:b->body)stmt(*x);scopes.pop_back();}else if(auto*d=dynamic_cast<const Decl*>(&s)){auto t=check(*d->init);if(!d->t.empty())require(t,d->t);scopes.back()[d->n]={d->t.empty()?t:d->t,d->mut};}else if(auto*a=dynamic_cast<const Set*>(&s)){auto t=get(a->n);bool mut=false;for(auto i=scopes.rbegin();i!=scopes.rend();++i)if(i->contains(a->n)){mut=i->at(a->n).second;break;}if(!mut)throw Error("type: assignment to immutable "+a->n);require(check(*a->v),t);}else if(auto*r=dynamic_cast<const Ret*>(&s))require(r->v?check(*r->v):"void",ret);else if(auto*e=dynamic_cast<const ExprStmt*>(&s))check(*e->v);}
public:explicit Checker(const std::vector<Fn>&f){for(auto&x:f)fs[x.n]=&x;}void run(){for(auto&[_,f]:fs){scopes={{}};ret=f->ret;for(auto&p:f->params)scopes.back()[p.n]={p.t,false};stmt(*f->body);}}
};
struct Cell{V v;bool mut;};struct Signal{V v;};
class VM{
 std::unordered_map<std::string,const Fn*>fs;std::vector<std::unordered_map<std::string,Cell>> env;
 Cell& get(const std::string&n){for(auto i=env.rbegin();i!=env.rend();++i)if(i->contains(n))return i->at(n);throw Error("runtime: unknown variable "+n);}
 V eval(const Expr&e){if(auto*l=dynamic_cast<const Lit*>(&e))return l->v;if(auto*n=dynamic_cast<const Name*>(&e))return get(n->n).v;if(auto*b=dynamic_cast<const Bin*>(&e)){auto a=eval(*b->a),c=eval(*b->b);if(b->op==K::EqEq)return a==c;if(b->op==K::BangEq)return a!=c;if(auto*x=std::get_if<int64_t>(&a)){auto y=std::get<int64_t>(c);switch(b->op){case K::Plus:return *x+y;case K::Minus:return *x-y;case K::Star:return *x*y;case K::Slash:if(!y)throw Error("runtime: division by zero");return *x/y;case K::Less:return *x<y;case K::Greater:return *x>y;default:break;}}throw Error("runtime: unsupported operation");}if(auto*c=dynamic_cast<const Call*>(&e)){if(c->n=="print"){auto v=eval(*c->args[0]);if(auto*x=std::get_if<int64_t>(&v))std::cout<<*x;else if(auto*x=std::get_if<bool>(&v))std::cout<<(*x?"true":"false");else std::cout<<std::get<std::string>(v);std::cout<<'\n';return int64_t(0);}std::vector<V>a;for(auto&x:c->args)a.push_back(eval(*x));return call(*fs.at(c->n),a);}throw Error("runtime: invalid expression");}
 void exec(const Stmt&s){if(auto*b=dynamic_cast<const Block*>(&s)){env.emplace_back();for(auto&x:b->body)exec(*x);env.pop_back();}else if(auto*d=dynamic_cast<const Decl*>(&s))env.back()[d->n]={eval(*d->init),d->mut};else if(auto*a=dynamic_cast<const Set*>(&s))get(a->n).v=eval(*a->v);else if(auto*r=dynamic_cast<const Ret*>(&s))throw Signal{r->v?eval(*r->v):V(int64_t(0))};else if(auto*e=dynamic_cast<const ExprStmt*>(&s))eval(*e->v);}
 V call(const Fn&f,const std::vector<V>&a){env.emplace_back();for(size_t i=0;i<a.size();++i)env.back()[f.params[i].n]={a[i],false};V v=int64_t(0);try{exec(*f.body);}catch(Signal&s){v=s.v;}env.pop_back();return v;}
public:explicit VM(const std::vector<Fn>&f){for(auto&x:f)fs[x.n]=&x;}void run(){auto i=fs.find("main");if(i==fs.end())throw Error("runtime: missing fn main");call(*i->second,{});}
};
}
int main(int argc,char**argv){try{if(argc<2||std::string(argv[1])=="help"){std::cout<<"Cobalt 0.1.0\nUsage: cobalt <tokens|check|run> file.co\n";return 0;}if(argc<3)throw cobalt::Error("expected a source file");std::ifstream in(argv[2]);if(!in)throw cobalt::Error("cannot open source file");std::string src((std::istreambuf_iterator<char>(in)),{});auto ts=cobalt::Lexer(src).run();std::string cmd=argv[1];if(cmd=="tokens"){for(auto&t:ts)std::cout<<t.line<<" "<<int(t.k)<<" "<<t.s<<"\n";return 0;}auto fs=cobalt::Parser(std::move(ts)).run();cobalt::Checker(fs).run();if(cmd=="check"){std::cout<<"OK: no type errors\n";return 0;}if(cmd=="run"){cobalt::VM(fs).run();return 0;}throw cobalt::Error("unknown command");}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}}
