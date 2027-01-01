# Syntax

## Items

| Written as                                      | Meaning                                        |
| ----------------------------------------------- | ---------------------------------------------- |
| `fn f(a: T, mut b: U) -> V { }`                 | a function                                     |
| `const fn f() { }`                              | one that can run in the compiler               |
| `fn f<T: A + B, N: usize, F: fn(T) -> U>() { }` | with parameters in `<>`                        |
| `fn f<T>() where T: A, S<T>: B { }`             | bounds behind `where`, also on `impl`          |
| `struct S { a: T, pub b: U }`                   | a struct                                       |
| `struct S(T, U);`, `struct S;`                  | without names, and without fields              |
| `enum E { A, B = 5, C(T), D { x: T } }`         | an enum                                        |
| `impl S { }`, `impl Trait for S { }`            | functions of a type                            |
| `impl S<u8> { }`                                | the same, only for one choice of its `<>`      |
| `trait T { fn f(&self); fn g() { } }`           | a trait                                        |
| `trait T<U>: A { type V; const N: u32; }`       | with a parameter, a type, a constant           |
| `type T<N: usize> = U where self < N;`          | a name for a type, with a condition or without |
| `const N: T = x;`, `static N: T = x;`           | [constants](../tour/consts.md)                 |
| `static mut N: T = x;`                          | memory that can change; each use is `unsafe`   |
| `macro m(x: Expr) -> Expr { }`                  | a [macro](../tour/macros.md)                   |
| `mod m { }`                                     | a module                                       |
| `use a::b;`, `use a::{b, c as d};`              | names of other modules                         |
| `extern "C" { fn f(x: i32); static s: i32; }`   | functions and variables of C                   |
| `pub` before an item                            | visible outside its module                     |
| `unsafe` before `fn` or `impl`                  | the caller, or the author, promises something  |
| `m!(...);`                                      | the items that a macro makes                   |

Items may also stand inside a block.

## Statements and expressions

| Written as                                          | Meaning                                                |
| --------------------------------------------------- | ------------------------------------------------------ |
| `let p = x;`, `let p: T = x;`, `let a;`             | variables; `p` is a [pattern](patterns.md)             |
| `let p = x else { };`                               | leaves if `p` does not fit                             |
| `x = y;`, `(a, b) = (b, a);`                        | assigns                                                |
| `x += y;`                                           | also `-= *= /= %= &= \|= ^= <<= >>=` and `+%= -%= *%=` |
| `{ ...; x }`                                        | a block, with the value `x`                            |
| `if c { } else if d { } else { }`                   | `c` may be `let p = x`, joined by `&&`                 |
| `match x { p => y, q if c => { } }`                 | the first arm that fits                                |
| `while c { }`, `loop { }`, `for p in x { }`         | loops                                                  |
| `'name: loop { }`, `'name: { }`                     | a label                                                |
| `break;`, `break 'name x;`, `continue;`             | the end of a loop, block or turn                       |
| `return;`, `return x;`                              | the end of a function                                  |
| `yield x;`, `yield each g;`                         | in a generator                                         |
| `f(x)`, `a.f(x)`, `S::f(x)`, `f::<T>(x)`            | calls                                                  |
| `a.x`, `a.0`, `a[i]`, `a[i..j]`, `a[i..]`, `a[..j]` | parts                                                  |
| `S { a: x, b, ..old }`, `S(x)`, `E::C(x)`           | makes a value                                          |
| `\|x\| y`, `\|x: T\| -> U { }`                      | a [closure](../tour/closures.md)                       |
| `m!(x)`                                             | a macro                                                |
| `unsafe { }`, `unsafe f(x)`                         | [allows](../tour/unsafe.md) what nobody checks         |
| `x?`                                                | the value, or [leaves](../tour/errors.md)              |
| `x as T`                                            | [converts](types.md#conversions)                       |
| `&x`, `&mut x`, `*x`                                | borrows, and what is behind                            |
| `a..b`, `a..=b`                                     | a range; `..=` has its end in it                       |

## Built in

| Name                              | Meaning                                         |
| --------------------------------- | ----------------------------------------------- |
| `assert!(c)`, `assert!(c, "why")` | ends the program if `c` is false                |
| `embed!("file")`                  | the text of a file beside this source           |
| `embed_bytes!("file")`            | its bytes, of any file, as `&[u8]`              |
| `panic!()`, `panic!("why")`       | ends the program                                |
| `todo!()`, `todo!("what")`        | the same, for what is not written yet           |
| `asm!("...", ...)`                | [instructions](../tour/asm.md); needs `unsafe`  |
| `a.len()`                         | the length of an array, slice or text           |
| `p.at(i)`                         | the pointer `i` elements further                |
| `p.read()`, `p.write(x)`          | moves out of memory, or into it; needs `unsafe` |
| `g.next()`                        | the next value of a generator                   |

## Macros

A macro stands in a module, and `pub` and `use` work for it.

| Kind       | Declaration                    | Use                          |
| ---------- | ------------------------------ | ---------------------------- |
| expression | `macro m(x: Expr) -> Expr`     | `m!(a)` in an expression     |
| items      | `macro m(x: Expr) -> Items`    | `m!(a);` between items       |
| attribute  | `macro m(item: Item) -> Items` | `#[m]` before an item        |
| derive     | `macro M(item: Item) -> Items` | `#[derive(M)]` before a type |

| Type     | What it is                        | As a              |
| -------- | --------------------------------- | ----------------- |
| `Expr`   | an expression, a block, or a name | parameter, result |
| `Type`   | a type                            | parameter         |
| `Item`   | a whole item                      | parameter         |
| `[Expr]` | all arguments that are left       | last parameter    |
| `Items`  | any number of items               | result            |

| In a macro                      | Meaning                                              |
| ------------------------------- | ---------------------------------------------------- |
| `quote { }`                     | a tree of code; only in macros                       |
| `$x`, `${ f(x) }`               | the tree of a variable, or of an expression          |
| `a + b`                         | joins `Items`                                        |
| `item.name()`                   | the name of an item, as a text                       |
| `item.isenum()`                 | whether it is an enum                                |
| `item.count()`, `item.field(i)` | its fields or variants                               |
| `item.type()`                   | its type, as in `impl T for ${item.type()}`          |
| `f.name()`, `f.type()`          | the name and type of a field or variant              |
| `f.count()`, `f.field(i)`       | the values of a variant                              |
| `x.len()`, `x[i]`               | the number of arguments of `[Expr]`, and one of them |
| `x.istext()`, `x.text()`        | whether an `Expr` is a text, and what is in it       |
| `text(s)`, `text(a, b)`         | a text of the program, or two joined                 |
| `number(n)`, `ident(s)`         | a number, and a name                                 |
| `error(s)`                      | stops, with an error at the call                     |

Names in a `quote` mean what they mean in the macro; names in an argument, and in `ident(...)`, what
they mean for the caller.

## Limits

| What                             | Limit      |
| -------------------------------- | ---------- |
| parameters of a function         | 60         |
| parameters in `<>`               | 64         |
| levels of nesting                | 256        |
| size of a type                   | 2 GB       |
| size of all source               | 4 GB       |
| steps of a constant or macro     | 50 million |
| memory of a constant or macro    | 64 MB      |
| calls inside one another in them | 1000       |
| macros inside one another        | 64         |
