# Performance

`lem build` optimizes with `O3` and across the whole program. This page lists what is left to you,
in the order that usually pays most.

## Measure

Use [`lem test -b`](test.md#measurements), or `perf` with a build with `-g`. Never measure `lem run`
without `-o:max`: it is made for fast builds.

## Checks

Checks for overflows and indices cost little, but one in an inner loop can keep LLVM from using
vectors. `lem check -c` lists all that stay. To get rid of one:

- Go through the elements with `for x in a`, which has no index.
- Compare lengths once, before the loop. All later indices follow from that.
- Use `+%` where wrapping around is right, as in a hash or a sum of `u32` in a `u64`.
- Give an index a type such as [`Below<N>`](../lang/cond.md#refinements).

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

`-a native`, or `cpu` in `cask.lem`, allows all instructions of a processor. Longer vectors help
loops over many numbers, and nothing else. See [Profiles](prof.md#the-processor).

## Memory

- What is read together belongs next to each other. An array of structs is good if a loop needs all
  fields, and one array for each field if it needs one of them.
- LEM orders the fields of a struct to waste no space, and puts the tag of an enum where a field has
  room for it. `size_of::<T>()` tells the result.
- Take small types in large arrays, such as `u32` in place of `usize` for an index.
- Take memory once, and use it again. An [`Arena`](../lang/alloc.md#arenas) is faster than many
  small values of their own, and `Vec::with(n)` saves the growing.
  [`#[no_alloc]`](../lang/effect.md) makes sure that a function takes none.
- Threads that write to different numbers in the same 64 bytes slow each other down. `#[align(64)]`
  keeps them apart.

## Calls

- A function in `<>` is compiled for each type, and can be copied into its caller. A call through
  `&dyn` or a `fn(...)` value cannot.
- Closures as `F: fn(T) -> U` cost nothing. See
  [Functions](../lang/fn.md#functions-that-take-functions).
- `#[cold]` on what handles errors keeps the usual way short.
- Leave `#[inline]` out, unless a measurement shows that it helps.

## Vectors

LLVM makes vectors of simple loops alone. If it does not:

- Look for a check, a call or a `break` in the loop.
- Try [`#[vectorize]`](../lang/attr.md#speed). Sums of floats keep the order of the loop, as another
  one gives other last digits. Add up several sums at once in the loop, and join them after it.

## Faster builds

| Do                                             | Because                                     |
| ---------------------------------------------- | ------------------------------------------- |
| use `lem check` while you write                | it needs no machine code                    |
| use `-o:dev` or `-o:raw` for tests             | LLVM takes most of the time of a build      |
| divide large files into modules                | functions of a module are compiled together |
| use `&dyn` for large functions with many types | each set of types is compiled               |
| keep `.lem/`                                   | it has all that did not change              |

`-t` shows where the time goes.

## Measurements

Measured with `cmake --build build -t bench` on a Ryzen 5 5500, with clang 23.1.7 and rustc 1.101.
The first table compiles a made-up program of 1000 functions, the same in each language:

| ms                              | lem | clang | rustc |
| ------------------------------- | --: | ----: | ----: |
| only look for errors            |  17 |    47 |   299 |
| debug build                     |  56 |   178 |   485 |
| optimized build                 | 299 |  1723 |  2490 |
| optimized, one function changed | 201 |       |       |
| nothing changed                 |   1 |       |       |

The C program is one file, so clang only uses one thread. `lem` uses all twelve, and so does `rustc`
where it can: an optimized build is one unit for it here, for the fastest program.

These programs do the same work in each language, optimized with `-O3` and LTO. The size is without
symbols:

| ms, and KB                 |     lem |    clang |     rustc |
| -------------------------- | ------: | -------: | --------: |
| `body`: planets            | 191 / 8 | 168 / 18 | 166 / 283 |
| `hash`: a table            | 155 / 3 | 151 / 14 | 155 / 279 |
| `mat`: products            | 215 / 6 | 213 / 14 | 215 / 282 |
| `parse`: a text of numbers | 327 / 4 | 318 / 14 | 331 / 280 |
| `sha`: SHA-256             | 244 / 4 | 243 / 14 | 250 / 280 |
| `sieve`: primes            | 140 / 3 | 137 / 14 | 130 / 279 |
| `sort`                     | 222 / 4 | 220 / 14 | 222 / 280 |
| `tree`: many small values  | 144 / 3 | 146 / 14 | 203 / 279 |

All three use LLVM, so the differences are small. LEM is slowest at `body`, where LLVM finds fewer
vectors. clang with `-ffp-contract=off`, which has the rules of LEM for floats, needs as many
instructions there.
