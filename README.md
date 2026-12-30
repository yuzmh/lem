<div align="center">

<img src="doc/assets/logo.svg" alt="The logo of LEM, a lime cut in half" width="144">

# LEM

[![License](https://img.shields.io/badge/license-MIT-blue)](LICENSE)
[![Version 0.2](https://img.shields.io/badge/version-0.2-blue)](CHANGELOG.md)
[![C17](https://img.shields.io/badge/C-17-blue)](CONTRIBUTING.md)
[![LLVM 23](https://img.shields.io/badge/LLVM-23-blue)](doc/install.md)

</div>

LEM is a systems language that compiles to native code. Programs without `#[unsafe]` cannot read
freed or missing memory, share memory that changes, or overflow without notice. There is no
collector and nothing to annotate with lifetimes. What cannot be proven at compile time is checked
at run time, and `lem check -c` shows where.

```rust
type Percent = u8 where self <= 100;

#[pre(b != 0)]
#[post(result <= a)]
fn div(a: u32, b: u32) -> u32 {
    a / b
}

// Nothing in here can stop the program, and the compiler has proven it.
#[no_panic]
fn middle(a: &[u8], low: usize, high: usize) -> u8 {
    if low < high && high <= a.len() {
        a[low + (high - low) / 2]
    } else {
        0
    }
}

macro square(x: Expr) -> Expr {
    quote { { let v = $x; v * v } }
}

fn main() {
    let p: Percent = 40;

    assert!(div(square!(10 + 2), 3) == 48);
    assert!(middle(&[1, 2, 3], 0, 3) == 2 && p < 50);
}
```

This is version 0.2. The language is not stable yet, and all of it may change. There are no
functions for files, threads or the network so far. The [changes](CHANGELOG.md) of each version are
listed.

[Installation](#installation) | [Quick start](doc/start.md) | [Language](doc/language/index.md) |
[The command](doc/tool/index.md)

## Ownership without lifetimes

Each value has one owner. The compiler reads the body of a function to find out what its result
borrows, and tells the callers:

```rust
fn second(a: &u32, b: &u32) -> &u32 {
    b
}

#[test]
fn inferred() {
    let mut a = 1u32;
    let b = 2u32;
    let r = second(&a, &b);

    a = 3; // only `b` can be in the result

    assert!(*r == 2 && a == 3);
}
```

## Any type, any size

Types and numbers are parameters alike. A closure is a type as well, and calling it costs nothing:

```rust
struct Grid<T, W: usize, H: usize> {
    cells: [[T; W]; H],
}

impl Grid<T, W, H> {
    fn each<F: fn(&mut T)>(&mut self, f: F) {
        for row in &mut self.cells {
            for x in row {
                f(x);
            }
        }
    }
}

#[test]
fn scales() {
    let mut g = Grid::<u32, 3, 2> {
        cells: [[1, 2, 3], [4, 5, 6]],
    };
    let by = 10u32;

    g.each(|x| {
        *x *= by;
    });

    assert!(g.cells[1][2] == 60);
}
```

## Macros in the same language

A macro is a function that runs in the compiler. It takes trees and returns trees. `derive` calls
such macros too, with the type behind it:

```rust
trait Fields {
    fn fields(&self) -> usize;
}

macro Fields(item: Item) -> Items {
    let name = ident(item.name());
    let n = number(item.count());

    quote { impl Fields for $name { fn fields(&self) -> usize { $n } } }
}

#[derive(Fields)]
struct Point {
    x: i32,
    y: i32,
}

#[test]
fn counts() {
    assert!(Point { x: 1, y: 2 }.fields() == 2);
}
```

[Macros and derives](doc/language/macros.md) writes a larger one step by step.

## Functions that wait

A generator returns one value after another. It is a state machine without memory from the heap, and
tasks are made of the same:

```rust
fn count(n: u32) -> gen<u32> {
    for i in 0..n {
        yield i;
    }
}

#[test]
fn sums() {
    let mut sum = 0;

    for x in count(4) {
        sum += x;
    }

    assert!(sum == 6);
}
```

## Memory that you control

`core` takes no memory. `alloc` has `Vec`, `String`, `Box`, `Rc` and `Arena`, and a program can
replace the [allocator](doc/language/alloc.md#your-own-allocator) of all of them:

```rust
use alloc::{format, list};

#[test]
fn grows() {
    let mut v = list!(1u32, 2);

    v.push(3);
    assert!(*format!("sum of ", v.len(), " is ", v[0] + v[1] + v[2]) == *"sum of 3 is 6");
}
```

The compiler knows no name of these casks, so you can [replace
`core`](doc/language/core.md#a-core-of-your-own), too. There also are
[atomics](doc/language/atomics.md), [assembly](doc/language/assembly.md) and calls [from and to
C](doc/language/ffi.md).

## Speed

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
| `bodies`: planets          | 191 / 8 | 168 / 18 | 166 / 283 |
| `hash`: a table            | 155 / 3 | 151 / 14 | 155 / 279 |
| `matrix`: products         | 215 / 6 | 213 / 14 | 215 / 282 |
| `parse`: a text of numbers | 327 / 4 | 318 / 14 | 331 / 280 |
| `sha256`                   | 244 / 4 | 243 / 14 | 250 / 280 |
| `sieve`: primes            | 140 / 3 | 137 / 14 | 130 / 279 |
| `sort`                     | 222 / 4 | 220 / 14 | 222 / 280 |
| `trees`: many small values | 144 / 3 | 146 / 14 | 203 / 279 |

All three use LLVM, so the differences are small. LEM is slowest at `bodies`, where LLVM finds fewer
vectors. clang with `-ffp-contract=off`, which has the rules of LEM for floats, needs as many
instructions there.

## Platforms and types

|            |                                                                                                 |
| ---------- | ----------------------------------------------------------------------------------------------- |
| Compiler   | Linux                                                                                           |
| Systems    | all that LLVM knows, and none; see [Targets](doc/tool/targets.md) for what is linked and tested |
| Processors | all of LLVM that are not for graphics                                                           |
| Integers   | 8 to 128 bits, with and without a sign                                                          |
| Floats     | `f32` and `f64`; `f16`, `f80` and `f128` when they are enabled                                  |
| Results    | programs, libraries for C, object files, assembly                                               |

## Installation

LEM is built from its source. This needs Linux, CMake 3.25, Ninja, a C and a C++ compiler, LLVM and
LLD 23, Z3, re2c, and Python 3 for the tests:

```sh
cmake --workflow --preset release
build/lem new hello
cd hello && ../build/lem run
```

See [Install](doc/install.md) for the packages. `lem help` lists all commands. A single file needs
no cask: `lem run file.em`.

## Contributing

See [Contributing](CONTRIBUTING.md) for the tests and the rules, and [How it
works](doc/how/pipeline.md) for the stages of the compiler.

## License

[MIT](LICENSE)
