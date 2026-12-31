# Reference

All that the language has, in short. The [guide](index.md) explains it with examples.

## Words

`as break const continue dyn else enum extern false fn for if impl in let loop macro match mod mut pub return static struct trait true type use where while yield`

`self`, `Self`, `quote`, `each` and the native types have a meaning only at certain places. All
other names are free: a letter or `_`, and then letters, digits and `_`.

## Literals

| Written as                             | Meaning                    |
| -------------------------------------- | -------------------------- |
| `42`, `1_000`, `0xff`, `0o17`, `0b101` | an integer                 |
| `42u8`                                 | an integer with a type     |
| `1.5`, `2e10`, `1.5f32`, `1f32`        | a float                    |
| `'a'`, `'\n'`, `'\u{e9}'`              | the number of a character  |
| `"text"`                               | a `&str`                   |
| `true`, `false`                        | a `bool`                   |
| `[1, 2, 3]`, `[0; 8]`                  | an array                   |
| `(1, true)`, `()`                      | a tuple, and the empty one |

Escapes: `\n \t \r \0 \\ \" \'`, `\x41`, `\u{e9}`. Comments: `// ...` and `/* ... */`.

## Types

| Type                               | Meaning                           | Size in bytes    |
| ---------------------------------- | --------------------------------- | ---------------- |
| `u8` to `u128`, `i8` to `i128`     | integers                          | 1 to 16          |
| `usize`, `isize`                   | integers as wide as an address    | 4 or 8           |
| `f16`, `f32`, `f64`, `f80`, `f128` | floats                            | 2, 4, 8, 16, 16  |
| `bool`                             | `true` or `false`                 | 1                |
| `()`, `never`                      | nothing, and what does not return | 0                |
| `[T; N]`, `(T, U)`                 | an array, a tuple                 | of the parts     |
| `&T`, `&mut T`                     | a reference                       | of a `usize`     |
| `&[T]`, `&mut [T]`, `&str`         | a reference with a length         | of two `usize`   |
| `&dyn Trait`, `&mut dyn Trait`     | a reference with a table          | of two `usize`   |
| `&dyn fn(T) -> U`                  | the same for what can be called   | of two `usize`   |
| `impl Trait`, `impl fn(T) -> U`    | a result whose type has no name   | of this type     |
| `*const T`, `*mut T`               | a pointer                         | of a `usize`     |
| `fn(T, U) -> V`                    | a function                        | of a `usize`     |
| `range<T>`                         | `a..b` as a value                 | of two `T`       |
| `gen<T>`                           | a [generator](gen.md)             | of its variables |
| `atomic<T>`                        | an [atomic](atomic.md)            | of a `T`         |

More in [Values and types](value.md).

## Items

| Written as                                      | Meaning                                              |
| ----------------------------------------------- | ---------------------------------------------------- |
| `fn f(a: T, mut b: U) -> V { }`                 | a function                                           |
| `const fn f() { }`                              | one that can run in the compiler                     |
| `fn f<T: A + B, N: usize, F: fn(T) -> U>() { }` | with parameters in `<>`                              |
| `struct S { a: T, pub b: U }`                   | a struct                                             |
| `struct S(T, U);`, `struct S;`                  | without names, and without fields                    |
| `enum E { A, B = 5, C(T), D { x: T } }`         | an enum                                              |
| `impl S { }`, `impl Trait for S { }`            | functions of a type                                  |
| `trait T { fn f(&self); fn g() { } }`           | a trait                                              |
| `trait T<U>: A { type V; const N: u32; }`       | with a parameter, a type and a constant; needs `A`   |
| `fn f<T>() where T: A, S<T>: B { }`             | with bounds behind `where`, also for an `impl`       |
| `type T<N: usize> = U where self < N;`          | another name for a type, with a condition or without |
| `const N: T = x;`, `static N: T = x;`           | [constants](const.md)                                |
| `macro m(x: Expr) -> Expr { }`                  | a [macro](macro.md)                                  |
| `mod m { }`                                     | a module                                             |
| `use a::b;`, `use a::{b, c as d};`              | names of other modules                               |
| `extern "C" { fn f(x: i32); }`                  | functions of C                                       |
| `pub` before an item                            | visible outside of its module                        |
| `m!(...);`                                      | the items that a macro makes                         |

## Statements and expressions

| Written as                                          | Meaning                                                          |
| --------------------------------------------------- | ---------------------------------------------------------------- |
| `let p = x;`, `let p: T = x;`, `let a;`             | variables; `p` is a [pattern](match.md)                          |
| `x = y;`, `x += y;`                                 | assigns. Also `-= *= /= %= &= \|= ^= <<= >>=` and `+%= -%= *%=`. |
| `{ ...; x }`                                        | a block, with the value `x`                                      |
| `if c { } else if d { } else { }`                   | `c` can be `let p = x`                                           |
| `match x { p => y, q if c => { } }`                 | the first arm that fits                                          |
| `while c { }`, `loop { }`, `for p in x { }`         | loops                                                            |
| `break;`, `break x;`, `continue;`                   | the end of a loop, or of a turn                                  |
| `return;`, `return x;`                              | the end of a function                                            |
| `yield x;`, `yield each g;`                         | in a generator                                                   |
| `f(x)`, `a.f(x)`, `S::f(x)`, `f::<T>(x)`            | calls                                                            |
| `a.x`, `a.0`, `a[i]`, `a[i..j]`, `a[i..]`, `a[..j]` | parts                                                            |
| `S { a: x, b }`, `S(x)`, `E::C(x)`                  | makes a value                                                    |
| `\|x\| y`, `\|x: T\| -> U { }`                      | a [closure](fn.md#closures)                                      |
| `m!(x)`                                             | a macro                                                          |
| `x?`                                                | the value, or [leaves](fn.md#errors)                             |
| `x as T`                                            | [converts](value.md#conversions)                                 |
| `&x`, `&mut x`, `*x`                                | borrows, and what is behind it                                   |

## Operators

Those at the top bind the strongest. Operators of one row go from left to right.

| Operators             | Meaning                                      |
| --------------------- | -------------------------------------------- |
| `f(x) a.b a[i] x?`    | behind a value                               |
| `- ! * & &mut`        | before a value                               |
| `as`                  | conversion                                   |
| `* / % *%`            | products                                     |
| `+ - +% -%`           | sums                                         |
| `<< >>`               | shifts                                       |
| `&`                   | and, for bits                                |
| `^`                   | exclusive or                                 |
| `\|`                  | or                                           |
| `== != < <= > >= <=>` | comparisons, which do not follow one another |
| `&&`                  | and, for `bool`                              |
| `\|\|`                | or, for `bool`                               |
| `.. ..=`              | ranges                                       |
| `= += -=` ...         | assignments                                  |

## Native functions

| Function                            | Meaning                                                               |
| ----------------------------------- | --------------------------------------------------------------------- |
| `size_of::<T>()`, `align_of::<T>()` | the bytes of a `T`, and what its address is a multiple of             |
| `slice_of(p, n)`, `slice_mut(p, n)` | a slice from a pointer. Needs `mem`.                                  |
| `text_of(bytes)`                    | a `&str` of bytes that are UTF-8. Needs `mem`.                        |
| `swap(a, b)`, `replace(a, x)`       | exchanges two places, or puts `x` into one and returns what was there |
| `core::mem::take(a)`                | the same with the default value                                       |
| `core::mem::keep(x)`                | `x`, about which the optimizer knows nothing                          |
| `a.len()`                           | the length of an array, a slice or a text                             |
| `p.at(i)`                           | the pointer `i` elements further                                      |
| `p.read()`, `p.write(x)`            | moves out of memory, or into it. Needs `mem`.                         |
| `g.next()`                          | the next value of a generator, an `Option`                            |
| `atomic::fence(order)`              | orders memory; see [Atomics](atomic.md)                               |
| `assert!(c)`                        | ends the program if `c` is false                                      |
| `panic!()`, `panic!("why")`         | ends the program                                                      |
| `asm!("...", ...)`                  | [instructions](asm.md). Needs `asm`.                                  |

| Of `atomic<T>`  |                                         |
| --------------- | --------------------------------------- |
| makes one       | `new`                                   |
| reads or writes | `load store swap cas`                   |
| computes        | `add sub and or xor min max`            |
| orders          | `relaxed acquire release acqrel seqcst` |

## In macros

| Name                                                   | Meaning                                            |
| ------------------------------------------------------ | -------------------------------------------------- |
| `Expr Type Item Items [Expr]`                          | the types of [trees](macro.md#the-kinds-of-macros) |
| `quote { }`, `$x`, `${ x }`                            | a tree, and others in it                           |
| `a + b`                                                | joins `Items`                                      |
| `item.name() item.isenum() item.count() item.field(i)` | what an item has                                   |
| `f.name() f.type() f.count() f.field(i)`               | what a field or a variant has                      |
| `text(s) number(n) ident(s)`                           | trees from values                                  |
| `error(s)`                                             | an error at the call                               |

## Attributes

[Attributes](attr.md) explains each of them.

| For            | Names                                                                            |
| -------------- | -------------------------------------------------------------------------------- |
| conditions     | `pre post inv`                                                                   |
| promises       | `pure no_alloc no_panic must_use`                                                |
| safety         | `unsafe`                                                                         |
| features       | `enable disable forbid`                                                          |
| choice         | `when test bench`                                                                |
| types          | `derive try bare repr packed align open dyn`                                      |
| speed          | `inline hot cold likely unlikely vectorize unroll target`               |
| linking        | `expose name section weak`                                                       |
| messages       | `deprecated allow deny`                                                          |
| standard casks | [`op drop copy gen tuple native panic alloc global`](core.md#a-core-of-your-own) |

Features: `f16 f80 f128 float range macro generic mem ffi asm atomic`, and `unsafe` for
`mem ffi asm`.

Names in `when`:
`os arch abi target word little big unix libc root cpu profile debug test bench has(...)`, and those
of `-d NAME=VALUE`.

The pages on [`core`](core.md), [`std`](std.md) and [`alloc`](alloc.md) list what the standard casks
have.
