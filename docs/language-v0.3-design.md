# Cobalt 0.3 language design

This document defines the next six language features. It is the specification target for the implementation; it does not claim that these features are already accepted by the 0.2 interpreter.

## 1. Enums and algebraic data types

Enums define a closed set of named variants. Variants may be unit-like or carry typed fields.

```cobalt
enum Status {
    Idle,
    Running,
    Failed { code: i64, message: str }
}
```

Construct unit variants as `Status::Idle` and payload variants as `Status::Failed { code: 2, message: "io" }`. Enum values are tagged values: the active variant determines which payload fields exist. Variant names are scoped by their enum.

## 2. Pattern matching and destructuring

`match` supports enum variant patterns, bindings, wildcard patterns, and literal patterns.

```cobalt
match (status) {
    Status::Idle => { print("idle"); },
    Status::Running => { print("running"); },
    Status::Failed { code, message } => {
        print(code);
        print(message);
    }
}
```

A binding pattern copies or binds the matched payload according to its type's value semantics. A wildcard ignores a value. The checker must reject duplicate variants, mismatched enum types, duplicate bindings, and non-exhaustive matches. Guards and expression-form match are separate later extensions.

## 3. Generics and traits

Generic parameters are declared in angle brackets and are substituted during type checking.

```cobalt
struct Pair<T> {
    first: T,
    second: T
}

fn identity<T>(value: T) -> T {
    return value;
}
```

Traits describe required behavior. Implementations are explicit and checked against the trait declaration.

```cobalt
trait Display {
    fn display(self) -> str;
}

impl Display for Counter {
    fn display(self) -> str {
        return "Counter";
    }
}
```

The first implementation should use compile-time monomorphization: instantiate concrete generic types/functions after type checking. No runtime type erasure or implicit dynamic dispatch is implied. Trait bounds constrain generic parameters, e.g. `fn show<T: Display>(value: T)`.

## 4. Type inference

Inference should be constraint-based within a function body, with declared function signatures as stable boundaries. The compiler may infer local binding types and generic arguments, but should require annotations where inference is ambiguous or recursive. Integer literals default to `i64` initially. Diagnostics should identify the source expression that introduced conflicting constraints.

Inference must not silently widen or coerce unrelated types. A future numeric-literal system may introduce explicit conversion rules.

## 5. Modules and imports

A source file may declare a module and import public names from another module.

```cobalt
module math;

pub fn square(value: i64) -> i64 {
    return value * value;
}
```

```cobalt
import math;

fn main() {
    print(math::square(4));
}
```

The initial resolver should map module paths to files under the project root, build a module graph, reject duplicate module definitions and import cycles where initialization semantics would be ambiguous, and enforce `pub` visibility. Imports are compile-time name resolution, not runtime loading.

## 6. References, ownership, and borrowing

The intended model is explicit ownership with references, not garbage collection.

```cobalt
fn inspect(value: &Counter) -> i64 {
    return value.current();
}

fn increment(value: &mut Counter) {
    value.increment();
}
```

A value has one owner. `&T` is a shared immutable borrow; `&mut T` is an exclusive mutable borrow. While a shared borrow is active, mutation is forbidden; while a mutable borrow is active, no other borrow may be used. References cannot outlive their owner. The checker must track borrow regions and reject dangling references, conflicting aliases, moves after use, and mutation through immutable references.

The implementation should introduce explicit move/borrow operations in the typed intermediate representation before changing runtime storage. Shared-pointer storage in the 0.2 interpreter is not an ownership implementation and must not be presented as one.

## Recommended implementation order

1. Add enum declarations, tagged runtime values, and enum construction.
2. Add enum patterns, destructuring bindings, duplicate-variant checks, and exhaustiveness checks.
3. Add generic type syntax and type substitution; then generic functions and structs.
4. Add trait declarations, explicit implementations, trait-bound checking, and monomorphization.
5. Add module declarations, file resolution, visibility, and import diagnostics.
6. Add references and ownership in the type checker/typed IR, then adapt runtime representation.

Each step must add positive and negative tests. A feature is complete only when lexer, parser, type checker, runtime/codegen (where applicable), diagnostics, docs, and CI tests agree.
