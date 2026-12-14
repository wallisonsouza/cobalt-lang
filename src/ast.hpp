#pragma once
#include "lexer.hpp"

namespace cobalt {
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


} // namespace cobalt
