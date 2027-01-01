# Performance

On this page: how to make a program, and a build, faster.

`melo build` optimizes with `O3` and across the whole program. This page lists what is left to you,
in the order that usually pays most.

## Measure

Use [`melo bench`](bench.md), or `perf` with a build with `-g`. Never measure `melo run`
without `-o max`: it is made for fast builds.

## Checks

Checks for overflows and indices cost little, but one in an inner loop can keep LLVM from using
vectors. `melo check -c` lists all that stay. To get rid of one:

- Go through the elements with `for x in a`, which has no index.
- Compare lengths once, before the loop. All later indices follow from that.
- Write loops so that the end is in the condition, as in `while i + 4 <= a.len()`. What the compiler
  finds out about loops is in [Proofs](../tour/proofs.md#how-the-compiler-proves).
- Use `+%` where wrapping around is right, as in a hash. Simple sums do not need it: in `max`, Melo
  asks once before the loop whether its turns are few enough for the sum to fit, and then checks
  none of them.
- Give an index a type such as [`Below<N>`](../tour/refine.md#a-type-with-a-parameter).

`#[no_panic]` on the function makes sure that no check comes back.

```rust
#[no_panic]
#[pre(a.len() == b.len())]
fn dot(a: &[u32], b: &[u32]) -> u64 {
    let mut all = 0u64;

    for i in 0..a.len() {
        all = all +% a[i] as u64 *% b[i] as u64;
    }

    all
}

#[test]
fn dots() {
    assert!(dot(&[1, 2, 3], &[4, 5, 6]) == 32);
}
```

## The processor

`-a native`, or `cpu` in `cask.melo`, allows all instructions of a processor. Longer vectors help
loops over many numbers, and nothing else. See [Profiles](prof.md#the-processor).

## Memory

- What is read together belongs next to each other. An array of structs is good if a loop needs all
  fields, and one array for each field if it needs one of them.
- Melo orders the fields of a struct to waste no space, and puts the tag of an enum where a field
  has room for it. `__size::<T>()` tells the result.
- Take small types in large arrays, such as `u32` in place of `usize` for an index.
- Take memory once, and use it again. An [`Arena`](../cask/arena.md) is faster than many
  small values of their own, and `Vec::with(n)` saves the growing.
  [`#[no_alloc]`](../tour/effects.md) makes sure that a function takes none.
- Threads that write to different numbers in the same 64 bytes slow each other down. `#[align(64)]`
  keeps them apart.

## Calls

- A function in `<>` is compiled for each type, and can be copied into its caller. A call through
  `&dyn` or a `fn(...)` value cannot.
- Closures as `F: fn(T) -> U` cost nothing. See
  [Functions](../tour/closures.md#taking-a-closure).
- `#[cold]` on what handles errors keeps the usual way short.
- Leave `#[inline]` out, unless a measurement shows that it helps.

## Vectors

LLVM makes vectors of simple loops alone. If it does not:

- Look for a check, a call or a `break` in the loop.
- Try [`#[vectorize]`](../ref/attr.md#speed). Sums of floats keep the order of the loop, as another
  one gives other last digits. Add up several sums at once in the loop, and join them after it.

## Faster builds

| Do                                             | Because                                     |
| ---------------------------------------------- | ------------------------------------------- |
| use `melo check` while you write               | it needs no machine code                    |
| use `-o dev` or `-o raw` for tests             | LLVM takes most of the time of a build      |
| divide large files into modules                | functions of a module are compiled together |
| use `&dyn` for large functions with many types | each set of types is compiled               |
| keep `out/.cache/`                             | it has all that did not change              |

`-t` shows where the time goes.

## Measurements

Measured with `cmake --build build -t bench` on a Ryzen 5 5500, with clang 23.1.7 and rustc 1.101.
The first table compiles a made-up program of 1000 functions, the same in each language, of which
ten call one another in a row:

| ms                              | melo | clang | rustc |
| ------------------------------- | ---- | ----- | ----- |
| only look for errors            | 18   | 49    | 301   |
| debug build                     | 90   | 181   | 470   |
| optimized build                 | 602  | 1598  | 2738  |
| optimized, one function changed | 125  |       |       |
| nothing changed                 | 2    |       |       |

The builds begin with an empty cache. 40 ms of each prepare [the standard
casks](cache.md#when-it-is-used), which later builds of the same cask do not do again.

The C program is one file, so clang only uses one thread. `melo` uses all twelve, and so does
`rustc` where it can: an optimized build is one unit for it here, for the fastest program.

These programs do the same work in each language, optimized with `-O3`, and with LTO for `rustc`.
The size is without symbols:

| ms, and KB                 | melo    | clang    | rustc     |
| -------------------------- | ------- | -------- | --------- |
| `body`: planets            | 163 / 7 | 166 / 18 | 165 / 283 |
| `hash`: a table            | 151 / 3 | 143 / 14 | 148 / 279 |
| `mat`: products            | 206 / 6 | 207 / 14 | 210 / 282 |
| `parse`: a text of numbers | 328 / 4 | 319 / 14 | 331 / 280 |
| `sha`: SHA-256             | 254 / 5 | 241 / 14 | 248 / 280 |
| `sieve`: primes            | 141 / 3 | 140 / 14 | 140 / 279 |
| `sort`                     | 224 / 4 | 219 / 14 | 223 / 280 |
| `tree`: many small values  | 150 / 3 | 147 / 14 | 203 / 279 |

All three use LLVM, so the differences are small. Melo is slowest at `hash` and `sha`, which take 5
to 7 % longer than in C. They check indices, and the C programs do not.
