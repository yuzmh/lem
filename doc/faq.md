# Limits and FAQ

## Limits

- **The language may still change** in each version before 1.0, without a way to keep old programs.
- **Files, threads and the network** come from C. The standard casks are [`core`](lang/core.md),
  [`std`](lang/std.md) and [`alloc`](lang/alloc.md) so far.
- **The compiler runs on Linux.** Its programs run on [many systems](tool/target.md), of which not
  all are tested.
- **A body is a part of the interface.** What a result may borrow follows from the body of a
  function, so a change there can break its callers; see [Ownership](lang/own.md#functions).
- **A trait has functions only**: no types, no constants and no parameters in `<>`.
- **An index of your own type is a `usize`**, and no range.
- **A macro sees trees, not types**; see [Limits](lang/macro.md#limits).
- **Limits of the compiler**: 60 parameters of a function, 64 parameters in `<>`, 256 levels of
  nesting, 2 GB for a type, and 4 GB of source.

## FAQ

**Is it Rust?** It looks like it, and has its ideas of ownership and traits. It has no lifetimes to
write, checks overflows in all builds, proves conditions, and has other macros. A program in Rust
does not compile as it is.

**What does `unsafe` allow?** Only what it names: `mem` for pointers, `ffi` for calls to C, and
`asm` for assembly. All other rules still hold. See [Effects and unsafe](lang/effect.md).

**Do the checks go away in fast builds?** No. They are what `+` and `a[i]` mean. Use `+%` to wrap
around, and [`#[no_panic]`](lang/cond.md#no-panics) for a proof that there is no check left.

**How slow are the checks?** Most of them are proven and cost nothing. `lem check -c` lists the
others. See [Performance](tool/perf.md#checks).

**Why does my call break after a change elsewhere?** The function returns something else than before
that borrows from its parameters. The error names the value that is still borrowed.

**Can I store references in a list?** Yes, `Vec<&T>` works. See [References in
containers](lang/own.md#references-in-containers).

**Why is my build slow the first time?** `lem build` uses `-O3` and optimizes across the whole
program. `lem run` and `lem test` do not. Later builds take what did not change from the
[cache](tool/cache.md).

**Do two builds give the same bytes?** Yes, for the same source, flags and version of `lem`. With
`cpu = native`, the processor has to be the same, too.

**Does `lem` start other programs?** Not to build. LLVM, LLD, Z3 and libgit2 are libraries that it
loads when they are needed. `lem run` and `lem test` start the program that they have built, or the
emulator that you name.

**Can C call LEM?** Yes, functions with `#[expose]`. See [C and other
languages](lang/ffi.md#from-c).

**Is there a formatter?** Not yet.

**How do I remove what LEM has made?** `lem clean`, or delete `out/` and `.lem/`.
`lem prune` only removes what is of no use any more.
