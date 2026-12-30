# Limits and FAQ

## Limits

- **The language may still change** in each version before 1.0, without a way to keep old programs.
- **There is no standard library.** `core` has `Option`, `Result`, a few traits and their derives.
  There are no strings that grow, no lists and no files; take them from C, or write them. The
  [cookbook](language/cookbook.md) has a list.
- **Only Linux**, and only processors.
- **A body is a part of the interface.** What a result may borrow follows from the body of a
  function. So a change there can break its callers; see
  [Ownership](language/ownership.md#functions).
- **No threads.** Memory that threads share has [atomics](language/atomics.md), but a thread itself
  comes from C.
- **A trait has functions only.** It has no types, no constants and no parameters in `<>`.
- **`main` has no parameters.** The arguments of the command line come from C, too.
- **A macro sees trees, not types.** It knows the names and the written types of a struct, but not
  what a name stands for; see [Limits](language/macros.md#limits).
- **Limits of the compiler**: 60 parameters of a function, 32 parameters in `<>`, 256 levels of
  nesting, 2 GB for a type, and 4 GB of source.
- An expression with many thousand `&&` in a row takes quadratic time.

## FAQ

**Is it Rust?** It looks like it, and has its ideas of ownership and traits. It has no lifetimes to
write, checks overflows in all builds, proves conditions, and has other macros. A program in Rust
does not compile as it is.

**What does `unsafe` allow?** Only what it names: `mem` for pointers, `ffi` for calls to C, and
`asm` for assembly. All other rules still hold. See [Effects and unsafe](language/effects.md).

**Do the checks go away in fast builds?** No. They are what `+` and `a[i]` mean. Use `+%` to wrap
around, and [`#[no_panic]`](language/conditions.md#no-panics) for a proof that there is no check
left.

**How slow are the checks?** Most of them are proven and cost nothing. `lem check -c` lists the
others. See [Performance](tool/performance.md#checks).

**Why does my call break after a change elsewhere?** The function returns something else than before
that borrows from its parameters. The error names the value that is still borrowed.

**Can I store references in a list?** Yes, `Vec<&T>` works. See [References in
containers](language/ownership.md#references-in-containers).

**Why can I not write `a[..2]`?** Both ends of a range have to be there: `a[0..2]`.

**Why is my build slow the first time?** `lem build` uses `-O3` and optimizes across the whole
program. `lem run` and `lem test` do not. Later builds take what did not change from the
[cache](tool/cache.md).

**Do two builds give the same bytes?** Yes, for the same source, flags and version of `lem`. With
`cpu = native`, the processor has to be the same, too.

**Does `lem` start other programs?** Not to build. LLVM, LLD, Z3 and libgit2 are libraries that it
loads when they are needed. `lem run` and `lem test` start the program that they have built.

**Can C call LEM?** Yes, functions with `#[export]`. See [C and other
languages](language/ffi.md#from-c).

**How do I remove what LEM has made?** `lem clean`, or delete `out/` and `.lem/`.
