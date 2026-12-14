# Cobalt 0.2 language notes

This document describes the syntax currently accepted by the prototype. It is intentionally narrower than the long-term language design.

## Data and behavior

A struct declares only the data layout:

~~~cobalt
struct Vec2 {
    x: i64,
    y: i64
}
~~~

An impl block associates functions with a struct without embedding those functions in the data declaration:

~~~cobalt
impl Vec2 {
    fn translated(self, dx: i64, dy: i64) -> Vec2 {
        return Vec2 {
            x: self.x + dx,
            y: self.y + dy
        };
    }
}
~~~

The first parameter of an instance method is explicitly named self. Its type is inferred from the impl target. Calls use member syntax:

~~~cobalt
let origin = Vec2 { x: 0, y: 0 };
let moved = origin.translated(4, 2);
~~~

Struct values currently use shared object storage in the interpreter. Assigning a field mutates that object. This is a prototype runtime behavior, not a finalized ownership or borrowing model.

## Bindings and functions

~~~cobalt
let immutable: i64 = 10;
var mutable = 20;

fn sum(a: i64, b: i64) -> i64 {
    return a + b;
}
~~~

Supported primitive types are i64, bool, and str. Local declarations can infer their type from the initializer.

## Control flow

Conditions use parentheses and must have type bool:

~~~cobalt
if (ready) {
    print("ready");
} else if (retry) {
    print("retry");
} else {
    print("stop");
}

while (count < 10) {
    count = count + 1;
}

for index in 0..10 {
    print(index);
}

loop {
    if (done) {
        break;
    }
    update();
}
~~~

The range end is exclusive. The range variable is immutable. break and continue are valid only inside loops.

## Match

Match is currently a statement. It accepts integer, boolean, and string literals plus the wildcard pattern:

~~~cobalt
match (status) {
    0 => { print("idle"); },
    1 => { print("running"); },
    _ => { print("unknown"); }
}
~~~

The prototype checks that literal pattern types agree with the matched value. It does not yet perform exhaustive-match analysis or support enum variants, destructuring, guards, or match expressions.

## Execution model and limitations

The compiler pipeline performs lexical analysis, parsing, and static type checking before the tree-walking interpreter executes the program. Functions and methods are statically resolved.

Not yet implemented: enums, generics, traits, modules, pointers/references, arrays/slices, floating-point types, closures, ownership/borrowing, expression-form match, exhaustive matching, definite-return analysis, and native code generation.
