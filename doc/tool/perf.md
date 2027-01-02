# Performance

On this page: how to make a program, and a build, faster.

`melo build` optimizes with the passes of `O3`. This page lists what is left to you, in the order
that usually pays most.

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
- Sums of floats keep the order of the loop, as another one gives other last digits. Add up several
  sums at once in the loop, and join them after it.
- Write it with [`Simd`](../cask/simd.md).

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

Measured on a Ryzen 5 5500 with twelve hardware threads under Linux x86-64, using Melo built
with ThinLTO, LLVM and clang 23.1.7 and rustc 1.101.0. To repeat the measurements:

```sh
make -j
python3 cask/melo/bench/speed/run.py out/max/melo
```

The generated program has 1,000 functions in chains of ten. Each function loops over three
numbers. C has the length in the loop bound, while Melo and Rust take a slice. Clang compiles
one file on one thread. Melo uses all twelve threads. Rust uses one code generation unit for
the optimized build.

| ms                              | melo | clang | rustc |
| ------------------------------- | ---- | ----- | ----- |
| only look for errors            | 26   | 49    | 310   |
| unoptimized build               | 46   | 173   | 468   |
| optimized build                 | 484  | 1545  | 2681  |
| optimized, one function changed | 121  |       |       |
| nothing changed                 | 1    |       |       |

The first three rows use a fresh directory per run. Times are the best of three checks or
two builds. The last two rows reuse the optimized build and take the best of three runs.
Melo uses `raw` and `max`. Peak memory in the fastest optimized build was 167 MiB for Melo,
149 MiB for clang and 208 MiB for rustc.

The next table shows the best of five runs in turns, and the size after removing symbols,
rounded down to whole KiB. C and Rust use optimization level 3, with full LTO for Rust.

| ms / KiB                   | melo      | clang      | rustc       |
| -------------------------- | --------- | ---------- | ----------- |
| `body`: planets            | 163.1 / 7 | 166.6 / 18 | 164.6 / 283 |
| `hash`: a table            | 153.5 / 4 | 140.7 / 14 | 145.4 / 279 |
| `mat`: products            | 203.4 / 9 | 208.2 / 14 | 206.9 / 282 |
| `parse`: a text of numbers | 329.7 / 5 | 318.3 / 14 | 330.2 / 280 |
| `sha`: SHA-256             | 255.3 / 5 | 239.7 / 14 | 247.2 / 280 |
| `sieve`: primes            | 123.6 / 4 | 124.0 / 14 | 127.9 / 279 |
| `sort`                     | 221.9 / 4 | 218.4 / 14 | 222.8 / 280 |
| `tree`: many small values  | 149.1 / 3 | 145.0 / 14 | 203.2 / 279 |

The largest difference from C was on `hash`, where Melo took 9.1 % longer.

### ThinLTO for the compiler

We built the compiler twice with `out/first/melo build -k melo`, once with `-l none` and once
with `-l thin`, writing separate executables with `-p`. We ran `check -k melo -c -t` five times
with each in alternation. Median time reported by Melo fell from 459.2 to 444.2 ms (3.3 %).
The executable grew from 2,159,552 to 2,470,296 bytes. Building it took 2.95 s without LTO and
4.45 s with ThinLTO in one run each. These figures describe the compiler itself. The programs
in the tables above use their own profiles.
