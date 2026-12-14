#pragma once
#include "core.hpp"

namespace cobalt {
// Execution-flow statements. Their parsing, checking and runtime handling
// are implemented by Parser, Checker and VM respectively.
struct If : Stmt { E condition; S thenBranch,elseBranch; };
struct While : Stmt { E condition; S body; };
struct For : Stmt { std::string name; E first,last; S body; };
struct Loop : Stmt { S body; };
struct Break : Stmt {};
struct Continue : Stmt {};
} // namespace cobalt
