# Cobalt

Cobalt is an experimental statically typed programming language with a C-like foundation and modern syntax. The reference implementation is written in C++23.

> **Status:** early prototype. The repository is being developed incrementally. Features are only considered implemented when source code and tests exist.

## Design goals

- Predictable, explicit low-level control.
- Static type checking and local type inference.
- Useful source diagnostics.
- Simple syntax and readable code.
- Abstractions designed for low or zero runtime overhead.

The long-term design includes structs, enums, pattern matching, generics, modules, explicit pointers/references, and result-based error handling. These are design goals, not claims about the current implementation.

## Planned compiler pipeline

1. Source management and diagnostics
2. Lexer / tokenization
3. Parser and abstract syntax tree
4. Name resolution and lexical scopes
5. Type checking and local inference
6. Interpreter for early execution
7. Later: native code generation and standard library

## Build requirements

- CMake 3.20+
- A C++23 compiler (GCC 13+, Clang 17+, or recent MSVC)

Build instructions and examples will be added with the first executable compiler milestone.

## License

MIT. See [LICENSE](LICENSE).
