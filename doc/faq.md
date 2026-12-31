# FAQ

## Is it Rust?

It looks like it, and has its owners, borrows, traits and patterns. A Rust program does not compile
as it is. The main differences:

| Rust                                 | Melo                                                    |
| ------------------------------------ | ------------------------------------------------------- |
| lifetimes are written                | [none](tour/returns.md): the compiler reads the body    |
| overflow wraps in release builds     | [checked in all builds](tour/numbers.md); `+%` wraps    |
| `assert!` and comments for rules     | [conditions](tour/contracts.md), proven or checked      |
| any function may panic               | [`#[no_panic]`](tour/proofs.md) is a proof              |
| `unsafe` allows everything at once   | [`mem`, `ffi` and `asm`](tour/unsafe.md) one at a time  |
| `macro_rules!` and procedural macros | [macros](tour/macros.md) are functions                  |
| `move` closures                      | [no `move`](tour/closures.md): it follows from the body |
| `async` and `await`                  | [generators](tour/tasks.md)                             |
| `println!("{}", x)`                  | `println!(x)`                                           |

## Do the checks go away in fast builds?

No. They are what `+` and `a[i]` mean. Use `+%` to wrap around, and
[`#[no_panic]`](tour/proofs.md) for a proof that there is no check left.

## How slow are the checks?

Most of them are proven, and cost nothing. `melo check -c` lists the others. See
[Performance](tool/perf.md#checks).

## Why does my call break after a change elsewhere?

A function returns something else than before, and it borrows from a parameter. The error names the
value that is still borrowed. See [What functions return](tour/returns.md#the-price).

## Can I keep references in a list?

Yes. `Vec<&T>` works, and the list borrows what you put into it. See
[Stored references](tour/returns.md#references-that-a-function-stores).

## Why is my build slow the first time?

`melo build` uses `-O3` and optimizes across the whole program. `melo run` and `melo test` do not.
Later builds take what did not change from the [cache](tool/cache.md).

## Do two builds give the same bytes?

Yes, for the same source, flags and version of `melo`. With `cpu = native`, the processor has to be
the same too.

## Does `melo` start other programs?

Not to build. LLVM, LLD, Z3 and libgit2 are libraries that it loads when they are needed. `melo run`
and `melo test` start the program they have built, or the emulator that you name.

## Can C call Melo?

Yes, the functions with `#[expose]`. See [Calling C](tour/ffi.md#c-calls-melo).

## Is there a formatter?

Not yet. See [What Melo does not do yet](limits.md).

## How do I remove what Melo has made?

`melo clean`, or delete `out/`. `melo prune` only removes what is of no use any more.
