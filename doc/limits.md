# What LEM does not do yet

This page lists what you will miss, so that you can decide before you write much code. LEM is at
version 0.1.0, the first one. What it can do is shown in the [tour](tour/index.md).

## The language

- **It may still change.** Before 1.0, a new version may stop accepting an old program, and there is
  no switch that keeps the old meaning.
- **No lifetimes to write means a price.** What the result of a function borrows follows from its
  body, so a change there can break its callers. A function that calls itself, and a call through
  a function value or a trait object, may borrow from all parameters. See [What functions
  return](tour/returns.md#the-price).
- **No format strings.** `println!` and `format!` write values one behind the other. There is no way
  to ask for a width, a number of digits after the point, or another base.
- **No `impl Trait` as a parameter.** Write `fn f<T: Trait>(x: T)`.
- **No `impl` for one choice of a generic type.** `impl Pair<u8>` is an error; an `impl` is for
  every `Pair<T>`.
- **No `..=` in a slice.** `a[..=2]` is an error. Write `a[..3]`.
- **No statics that can be assigned.** Use an [`Atomic`](tour/atomics.md).
- **A `Box<dyn fn(...)>` cannot change what it took.** A closure that does so is an error there.
  See [Closures](tour/closures.md#different-closures).
- **No `async` or `await`.** [Tasks](tour/tasks.md) are generators, and there is no executor.
- **No unions.** An `enum` or [`__bits`](ref/native.md) does most of what they are used for.
- **A macro sees trees, not types.** See [what macros cannot
  do](tour/macros.md#what-macros-cannot-do).

## The casks

The [standard casks](cask/index.md) are small. There is nothing for:

- files, directories, processes and the environment;
- reading what is typed, or the arguments of the program: `main` has no parameters;
- threads, locks and channels, except for [atomics](tour/atomics.md);
- the network;
- time, random numbers, and functions of math such as `sin` or `log`;
- formats such as JSON.

Take these from C; see [Calling C](tour/ffi.md). Such code needs `#[unsafe(ffi)]`.

There is also no chain of methods on generators as in `a.map(f).filter(g)`. Write
[`iter::map(a, f)`](cask/iter.md), or a `for` loop.

## The tools

- **The compiler runs on Linux only.** It builds programs for [many systems](tool/target.md), and
  not all of them have been tested.
- **No registry of casks.** A dependency is a folder or a Git repository.
- **No formatter, no language server, no generator of documentation.**
- **One error for each function** at a time.
- **Debuggers do not know LEM.** They read it as Rust; see [Debugging](tool/debug.md).

## Fixed limits

| What                                   | Limit      |
| -------------------------------------- | ---------- |
| parameters of a function               | 60         |
| parameters in `<>`                     | 64         |
| levels of nesting                      | 256        |
| macros that call one another           | 64 levels  |
| size of a type                         | 2 GB       |
| size of all source                     | 4 GB       |
| steps of one run in the compiler       | 50 million |
| memory of one run in the compiler      | 64 MB      |
| calls inside one another in a constant | 1000       |

Ideas and reports of mistakes are welcome where the source of LEM is.
