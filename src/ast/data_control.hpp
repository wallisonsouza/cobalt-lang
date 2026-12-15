#pragma once
#include "core.hpp"

namespace cobalt {
// Data declarations and data-oriented control flow.
struct FieldInit { std::string name; E value; };
struct StructInit : Expr { std::string typeName; std::vector<FieldInit> fields; };
struct Field { std::string name,typeName; };
struct StructDecl { std::string name; std::vector<Field> fields; };

struct EnumVariant { std::string name; std::vector<std::string> payloadTypes; };
struct EnumDecl { std::string name; std::vector<EnumVariant> variants; };

struct MatchArm { std::string pattern; K patternKind=K::Id; std::string binding; S body; };
struct Match : Stmt { E value; std::vector<MatchArm> arms; };

struct Program { std::vector<StructDecl> structs; std::vector<EnumDecl> enums; std::vector<Function> functions; };
} // namespace cobalt
