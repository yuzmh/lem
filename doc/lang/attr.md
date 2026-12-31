# Attributes

An attribute says something about code to the compiler. `#[...]` is for what follows it, and
`#![...]` for what is around it: a file, a module or a block. Several can stand in one pair of
brackets, with commas between them. An unknown one is an error, unless a
[macro](macro.md#attributes) has its name.

```rust
#[inline, pure]
#[pre(x < 1000)]
fn square(x: u32) -> u32 {
    x * x
}

#[test]
fn squares() {
    assert!(square(12) == 144);
}
```

## Conditions and promises

| Attribute               | On               | Meaning                                               |
| ----------------------- | ---------------- | ----------------------------------------------------- |
| `pre(c)`                | functions        | has to hold at each call; see [Conditions](cond.md)   |
| `post(c)`               | functions        | holds for `result` when the function returns          |
| `inv(c)`                | structs          | always holds for `self`                               |
| `pure`                  | functions        | changes no memory of others; see [Effects](effect.md) |
| `no_alloc`              | functions        | takes no memory from the heap                         |
| `no_panic`              | functions        | cannot end the program                                |
| `unsafe(mem, ffi, asm)` | expressions      | allows these capabilities                             |
| `unsafe(mem, ffi, asm)` | functions        | callers need them                                     |
| `must_use`              | functions, types | a result that nobody uses is a warning                |

## Features

| Attribute         | On        | Meaning                                 |
| ----------------- | --------- | --------------------------------------- |
| `enable(f, ...)`  | any scope | turns [features](feat.md) on            |
| `disable(f, ...)` | any scope | turns them off                          |
| `forbid(f, ...)`  | any scope | turns them off for all inside, for good |

## Choosing code

| Attribute     | On                | Meaning                                                   |
| ------------- | ----------------- | --------------------------------------------------------- |
| `when(c)`     | items, statements | the code is only there if `c` is true; see [below](#when) |
| `test`        | functions         | a [test](../tool/test.md)                                 |
| `test(panic)` | functions         | a test that has to end with a panic                       |
| `bench`       | functions         | a [measurement](../tool/test.md#measurements)             |

## Types

| Attribute            | On                     | Meaning                                                                                      |
| -------------------- | ---------------------- | -------------------------------------------------------------------------------------------- |
| `derive(A, B)`       | structs, enums         | writes an `impl` for each; see [Derives](macro.md#derives)                                   |
| `try`                | enums                  | `?` works with it; see [Errors](fn.md#errors)                                                |
| `bare`               | enums                  | its variants need no path anywhere                                                           |
| `repr(c)`            | structs, enums         | the [layout](struct.md#layout) of C                                                          |
| `repr(u8)` and so on | enums                  | the type of the number of the variant                                                        |
| `packed`             | structs                | no padding                                                                                   |
| `align(n)`           | structs, `static`      | begins at a multiple of `n`                                                                  |
| `atomic`             | structs with one field | changes behind a `&`, by [atomic](atomic.md) functions only                                  |
| `open`               | traits                 | an `impl` can have other types in its functions, as [operators](struct.md#operators) do      |
| `dyn`                | structs                | one that owns a value behind a pointer can own an [object](generic.md#objects-with-an-owner) |

[Others](core.md#a-core-of-your-own) tell the compiler what the items of `core` are for, and
`global` names an [allocator](alloc.md#your-own-allocator).

## Speed

These are hints. They never change what a program does.

| Attribute                   | On        | Meaning                                                   |
| --------------------------- | --------- | --------------------------------------------------------- |
| `inline`                    | functions | better copy it into its callers                           |
| `inline(always)`            | functions | always do so, also if it is large; `raw` has no copies    |
| `inline(never)`             | functions | never do so                                               |
| `hot`                       | functions | runs often: optimize it more                              |
| `cold`                      | functions | runs rarely: keep it out of the way                       |
| `likely`, `unlikely`        | `if`      | its condition is mostly true, or mostly false             |
| `vectorize`, `vectorize(n)` | loops     | use vectors, of `n` elements                              |
| `unroll(n)`                 | loops     | write the body out `n` times                              |
| `target(f, ...)`            | functions | may use instructions such as `avx2`; see [below](#target) |

```rust
fn sum(a: &[u32]) -> u32 {
    let mut n = 0u32;

    #[vectorize(8)]
    for x in a {
        n +%= *x;
    }

    #[unlikely]
    if n == 0 {
        return 1;
    }

    n
}

#[test]
fn hints() {
    assert!(sum(&[1, 2, 3]) == 6);
}
```

## Linking

| Attribute      | On                  | Meaning                                                     |
| -------------- | ------------------- | ----------------------------------------------------------- |
| `expose`       | functions, `static` | others can call it, by its own name; see [C](ffi.md#from-c) |
| `name("x")`    | functions, `static` | its name for the linker                                     |
| `section("x")` | functions, `static` | the section of the program it is in                         |
| `weak`         | functions, `static` | another one with the same name replaces it                  |

## Messages

| Attribute            | On        | Meaning                              |
| -------------------- | --------- | ------------------------------------ |
| `deprecated("text")` | items     | using it is a warning with this text |
| `allow(unused)`      | any scope | no warnings about what nobody uses   |
| `deny(unused)`       | any scope | these warnings are errors            |

`lem -w` makes errors of all warnings.

## When

`when` keeps an item or a statement only if its condition is true. What is left out is parsed, and
not checked:

```rust
#[when(os == "linux")]
fn lines() -> u32 {
    10
}

#[when(os != "linux")]
fn lines() -> u32 {
    13
}

#[when(arch == "x86_64" && has(avx512f))]
fn wide() -> bool {
    true
}

#[when(!(arch == "x86_64" && has(avx512f)))]
fn wide() -> bool {
    false
}

#[test]
fn chosen() {
    assert!(lines() == 10 && (wide() || true));
}
```

| Name            | Value                                                                                            |
| --------------- | ------------------------------------------------------------------------------------------------ |
| `os`            | the [system](../tool/target.md#names): `"linux"`, `"windows"`, `"none"`, and so on               |
| `arch`          | the processor, such as `"x86_64"` or `"aarch64"`                                                 |
| `abi`           | the library for C, such as `"gnu"` or `"musl"`                                                   |
| `target`        | all three, such as `"linux/x86_64-gnu"`                                                          |
| `word`          | the bits of an address: `"64"`, `"32"` or `"16"`                                                 |
| `little`, `big` | whether the lowest byte of a number is first, or last                                            |
| `unix`, `libc`  | whether the system is like Unix, and has a library for C                                         |
| `profile`       | the [profile](../tool/prof.md), such as `"max"`                                                  |
| `debug`         | whether the program has information for debuggers                                                |
| `test`, `bench` | whether this is a build for `lem test`, or for `lem bench`                                       |
| `root`          | whether the processor has an instruction for square roots                                        |
| `has(f)`        | whether the processor of the build has this [feature](../tool/target.md#processors-and-features) |
| others          | what the command line gives with `-d NAME=VALUE`, as a text                                      |

They are joined with `==`, `!=`, `&&`, `||` and `!`. This program is for a server or a desktop:

```lem
#[when(kind == "server")]
fn threads() -> u32 { 64 }
```

```sh
lem build -d kind=server
```

## Target

A build is for one processor, which `-a` or [`cpu`](../tool/cask.md#profiles-and-targets) names.
`target` allows more for one function:

```lem
#[target(avx2)]
fn fast(a: &[f32]) -> f32 { ... }
```

Call it only where the processor has these instructions. Whether it does is not checked.
