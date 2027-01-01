# Your own core

On this page: how the compiler finds what it needs, and how to replace `core`.

The compiler knows no name of `core`. An attribute says what a declaration is for, so another cask
can take its place.

| Attribute         | On                        | What it is for                                          |
| ----------------- | ------------------------- | ------------------------------------------------------- |
| `op(add)`         | a trait with one function | an [operator](#operators-that-can-be-named)             |
| `op(add_assign)`  | a trait with one function | `+=` and the others                                     |
| `op(index)`       | a trait with one function | `a[i]`; also `index_mut deref deref_mut next from`      |
| `drop`            | a trait with one function | the end of a value                                      |
| `copy`            | a trait without functions | values that are copied                                  |
| `range`           | a struct like `Range`     | what `a..b` is as a value                               |
| `atomic`          | a struct with one field   | what several threads change                             |
| `try`             | an enum with two variants | [`?`](../tour/errors.md)                                |
| `bare`            | an enum                   | its variants need no path                               |
| `tuple`           | a function                | what writes an `impl` for tuples                        |
| `panic`           | a function                | what a failed check calls                               |
| `part`            | a function of `str`       | `s[a..b]`                                               |
| `rem`             | a function                | `%` of floats                                           |
| `alloc`, `global` | a trait, a static         | [where memory comes from](arena.md#your-own-allocator)  |
| `args`            | a static with a `name`    | gets the address of the arguments when a program starts |
| `send`            | a trait without functions | what other threads can have                             |
| `open`            | a trait                   | an `impl` may have other types in its functions         |

## Operators that can be named

`add sub mul div rem and or xor shl shr eq cmp not neg`, and `add_assign` to `shr_assign` for the
first ten.

This is the whole trait for `+`:

```melo
#[op(add)]
#[open]
pub trait Add {
    fn add(self, other: Self) -> Self;
}
```

## Replacing it

Copy the folder `std/core` of Melo, change it, and name it in `cask.melo`:

```ini
[dep]
core = ../mine
```

`core = none`, or the flag `-n`, leaves `core` and `std` out. A program then needs only the traits
of what it uses: one that never writes `a + b` for its own types needs no `Add`.

A dependency with the name of another standard cask, such as `os` or `alloc`, takes its place in the
same way, for `std` too. Give yours another name if it is not meant to.

## Where the casks are

`melo` looks for the standard casks in the folder `std` beside it, in `share/melo/std` of an
installation, and in `~/.melo/VERSION`. If they are nowhere, it reads them once from the Git
repository in the variable `MELO_STD`. `MELO_HOME` names another folder than `~/.melo`.

Next: [Cookbook](../cook/index.md).
