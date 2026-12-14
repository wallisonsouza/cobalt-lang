# Cobalt

Cobalt is an experimental statically typed programming language with a C-like foundation and modern syntax. Its reference implementation is written in C++23.

> **Status: early prototype (0.1.0).** This is a small working language core, not yet a production compiler.

## Current implementation

- Lexer with line-based source locations and comments.
- Recursive-descent parser and AST.
- Function declarations, typed parameters and return types.
- `let` immutable and `var` mutable local declarations.
- `i64`, `bool` and `str` values.
- Integer, boolean and string literals.
- Arithmetic and basic comparison/equality expressions.
- Function calls and built-in `print(...)`.
- Lexical scopes and local type inference.
- Static type checking before execution.
- Tree-walking interpreter.
- CLI commands: `tokens`, `check`, `run`, `help`.

## Not implemented yet

Control-flow statements (`if`, `while`), floating-point values, structs, enums, pattern matching, generics, modules, pointers/references, arrays/slices, a standard library, and native code generation are not implemented in this milestone.

## Build requirements

- CMake 3.20+
- A C++23 compiler (GCC 13+, Clang 17+, or recent MSVC)

## Build

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
```

## Run the example

```sh
./build/cobalt check examples/hello.co
./build/cobalt run examples/hello.co
./build/cobalt tokens examples/hello.co
```

Example:

```cobalt
fn add(a: i64, b: i64) -> i64 {
    return a + b;
}

fn main() -> i64 {
    let answer = add(20, 22);
    print("The answer is:");
    print(answer);
    return 0;
}
```

## Roadmap

1. Improve diagnostics and source spans.
2. Add control flow and more expression types.
3. Add name resolution and stronger type rules.
4. Add structs, enums and pattern matching.
5. Design modules, generics and explicit memory operations.
6. Evaluate native code generation.

## License

MIT. See [LICENSE](LICENSE).
