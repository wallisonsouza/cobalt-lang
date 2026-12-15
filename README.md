# Cobalt

Cobalt is an experimental statically typed programming language with a C-like foundation and modern syntax. The reference implementation is written in C++23.

> **Status: 0.2.0 prototype.** The language has an interpreter pipeline for the documented subset. It is not yet a production or native-code compiler.

## Implemented

### Types and data
- i64, bool, and str.
- struct declarations with typed fields.
- enum declarations with unit and single-payload variants.
- Enum variant construction and payload extraction through match.
- Struct construction with named fields.
- Member reads and member assignment.
- impl Type blocks that define methods separately from data declarations.
- Methods with an explicit self parameter.

### Functions and expressions
- Free functions, typed parameters, and return types.
- let immutable and var mutable bindings.
- Local type inference.
- Function and method calls.
- Integer arithmetic, comparisons, equality, and logical && / ||.
- Unary - and !.
- Built-in print(...).

### Control flow
- if / else and chained else if.
- while.
- Range-based for name in start..end (end-exclusive).
- Infinite loop.
- break and continue.
- Statement-form match with integer, boolean, string, enum-variant, payload-binding, and wildcard (_) patterns.
- Exhaustive matching for enums, with duplicate and invalid variant checks.

### Compiler pipeline and tools
- Lexer with line tracking and line comments.
- Recursive-descent parser and AST.
- Static type checking before execution.
- Lexical scopes.
- Tree-walking interpreter.
- CLI commands: tokens, check, run, and help.

## Example: data separated from behavior

~~~cobalt
struct Counter {
    value: i64
}

impl Counter {
    fn increment(self) {
        self.value = self.value + 1;
    }

    fn current(self) -> i64 {
        return self.value;
    }
}

fn main() -> i64 {
    var counter = Counter { value: 0 };

    for i in 0..3 {
        counter.increment();
    }

    if (counter.current() == 3) {
        print("three");
    } else {
        print("unexpected");
    }

    match (counter.current()) {
        3 => { print("matched"); },
        _ => { print("other"); }
    }

    return 0;
}
~~~

A struct describes the shape of data. An impl block adds operations to that type without placing behavior inside the data declaration. Methods receive the object through an explicit self parameter.

## Build

Requirements:
- CMake 3.20+
- A C++23 compiler (GCC 13+, Clang 17+, or recent MSVC)

~~~sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
ctest --test-dir build --output-on-failure
~~~

## Run

~~~sh
./build/cobalt check examples/hello.co
./build/cobalt run examples/hello.co
./build/cobalt check examples/control_flow_and_impl.co
./build/cobalt run examples/control_flow_and_impl.co
./build/cobalt check examples/enums_and_adts.co
./build/cobalt run examples/enums_and_adts.co
./build/cobalt tokens examples/control_flow_and_impl.co
~~~

## Source layout

The implementation is split by compiler responsibility and language feature:

```text
src/
  main.cpp                 CLI entry point
  lexer.hpp                tokens and lexical analysis
  ast.hpp                  AST umbrella header
  ast/
    core.hpp               expressions, declarations and common AST nodes
    flow_control.hpp       if, while, for, loop, break and continue nodes
    data_control.hpp       struct declarations/construction and match nodes
  parser.hpp               recursive-descent parser
  types.hpp                runtime values, objects and execution signals
  checker.hpp              static type checking
  vm.hpp                   tree-walking interpreter
```

The AST feature headers are intentionally separate: adding a new control-flow construct should not require mixing its node definition with struct/match data nodes. The parser, checker and VM consume the shared AST through `ast.hpp`.

## Current limitations

This milestone supports enums with unit variants and variants carrying one typed payload, plus exhaustive statement-form matching and one payload binding. It does not yet implement multiple named/tuple payload fields, nested destructuring, match guards, expression-form match, generics, traits/interfaces, modules/imports, pointers/references, arrays/slices, floating-point values, closures, mutable for-loop variables, definite-return analysis, or native code generation. Struct fields are currently mutable through a struct value; ownership and borrowing rules are not implemented.

The implementation is intentionally being expanded in small, testable milestones. See the commit history for progress.

## License

MIT. See LICENSE.


## Next language milestone

The design target for enums, destructuring patterns, generics, traits, stronger type inference, modules, and ownership/references is documented in [the Cobalt 0.3 design](docs/language-v0.3-design.md). This is a specification, not a claim that these features are implemented in the current interpreter.
