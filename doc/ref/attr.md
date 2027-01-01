# Attributes

An attribute says something about code to the compiler. `#[...]` is for what follows it, and
`#![...]` for what is around it: a file, a module or a block. Several can stand in one pair of
brackets, with commas between them. An unknown one is an error, unless a
[macro](../tour/derives.md#attribute-macros) has its name.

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

| Attribute               | On               | Meaning                                                          |
| ----------------------- | ---------------- | ---------------------------------------------------------------- |
| `pre(c)`                | functions        | has to hold at each call; see [Conditions](../tour/contracts.md) |
| `post(c)`               | functions        | holds for `result` when the function returns                     |
| `inv(c)`                | structs          | always holds for `self`                                          |
| `pure`                  | functions        | changes no memory of others; see [Effects](../tour/effects.md)   |
| `no_alloc`              | functions        | takes no memory from the heap                                    |
| `no_panic`              | functions        | cannot end the program                                           |
| `unsafe(mem, ffi, asm)` | expressions      | allows these capabilities                                        |
| `unsafe(mem, ffi, asm)` | functions        | callers need them                                                |
| `must_use`              | functions, types | a result that nobody uses is a warning                           |

## Features

| Attribute        | On        | Meaning                                  |
| ---------------- | --------- | ---------------------------------------- |
| `enable(f, ...)` | any scope | turns [features](../tour/features.md) on |
| `forbid(f, ...)` | any scope | turns them off for all inside, for good  |

## Choosing code

| Attribute     | On                | Meaning                                                    |
| ------------- | ----------------- | ---------------------------------------------------------- |
| `when(c)`     | items, statements | the code is only there if `c` is true; see [when](when.md) |
| `test`        | functions         | a [test](../tool/test.md)                                  |
| `test(panic)` | functions         | a test that has to end with a panic                        |
| `bench`       | functions         | a [measurement](../tool/bench.md)                          |

## Types

| Attribute            | On                     | Meaning                                                                                         |
| -------------------- | ---------------------- | ----------------------------------------------------------------------------------------------- |
| `derive(A, B)`       | structs, enums         | writes an `impl` for each; see [Derives](../tour/derives.md)                                    |
| `default`            | variants               | what `#[derive(Default)]` of the enum begins with                                               |
| `try`                | enums                  | `?` works with it; see [Errors](../tour/errors.md)                                              |
| `bare`               | enums                  | its variants need no path anywhere                                                              |
| `repr(c)`            | structs, enums         | the [layout](../tour/layout.md) of C                                                            |
| `repr(u8)` and so on | enums                  | the type of the number of the variant                                                           |
| `packed`             | structs                | no padding                                                                                      |
| `align(n)`           | structs, `static`      | begins at a multiple of `n`                                                                     |
| `atomic`             | structs with one field | changes behind a `&`, by [atomic](../tour/atomics.md) functions only                            |
| `open`               | traits                 | an `impl` can have other types in its functions, as [operators](../tour/operators.md) do        |
| `dyn`                | structs                | one that owns a value behind a pointer can own an [object](../tour/objects.md#owning-an-object) |

[Others](../cask/owncore.md) tell the compiler what the items of `core` are for, and
`global` names an [allocator](../cask/arena.md#your-own-allocator).

## Speed

These are hints. They never change what a program does.

| Attribute                   | On        | Meaning                                                    |
| --------------------------- | --------- | ---------------------------------------------------------- |
| `inline`                    | functions | better copy it into its callers                            |
| `inline(always)`            | functions | always do so, also if it is large; `raw` has no copies     |
| `inline(never)`             | functions | never do so                                                |
| `cold`                      | functions | runs rarely: keep it out of the way                        |
| `likely`, `unlikely`        | `if`      | its condition is mostly true, or mostly false              |
| `vectorize`, `vectorize(n)` | loops     | use vectors, of `n` elements                               |
| `unroll(n)`                 | loops     | write the body out `n` times                               |
| `target(f, ...)`            | functions | may use instructions such as `avx2`; see [target](#target) |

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

| Attribute      | On                  | Meaning                                                                   |
| -------------- | ------------------- | ------------------------------------------------------------------------- |
| `expose`       | functions, `static` | others can call it, by its own name; see [C](../tour/ffi.md#c-calls-melo) |
| `name("x")`    | functions, `static` | its name for the linker                                                   |
| `section("x")` | functions, `static` | the section it is in, on macOS with its segment: `"__TEXT,__x"`           |
| `thread`       | `static mut`        | each thread has one of its own, and begins with the same value            |
| `weak`         | functions, `static` | another one with the same name replaces it                                |

## Messages

| Attribute            | On        | Meaning                              |
| -------------------- | --------- | ------------------------------------ |
| `deprecated("text")` | items     | using it is a warning with this text |
| `allow(unused)`      | any scope | no warnings about what nobody uses   |

`melo -w` makes errors of all warnings.

## target

A build is for one processor, which `-a` or [`cpu`](machine.md) names. `target` allows more
instructions for one function:

```melo
#[target(avx2)]
fn fast(a: &[f32]) -> f32 { ... }
```

Call it only where the processor has these instructions. Whether it does is not checked.
