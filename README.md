# LEM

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
    if low < high && high <= a.len() { a[low + (high - low) / 2] } else { 0 }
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

This is version 0.1, a first working part of the language. [What is
missing](doc/language.md#missing) is a long list, there is no standard library, and all of it may
change.

## Start

This needs Linux, CMake 3.25, Ninja, a C and a C++ compiler, LLVM and LLD 23, Z3, re2c and Python 3
for the tests.

```sh
cmake --workflow --preset release
build/lem new hello
cd hello && ../build/lem run
```

`lem -h` lists all commands. A single file needs no package: `lem run file.em`.

## Speed

Measured by `cmake --build build -t bench` on a Ryzen 5 5500 with clang 23.1.7 and rustc 1.101. The
first table compiles a made-up program of 2000 functions and 44 000 lines, the same in each
language.

| ms                             |   lem |  clang | rustc |
| ------------------------------ | ----: | -----: | ----: |
| only look for errors           |    54 |    115 |   662 |
| debug build                    |   121 |    408 |  1085 |
| optimized build                |  1040 | 13 241 |  1336 |
| debug, one function changed    |    87 |        |       |
| optimized, one function changed |  322 |        |       |
| nothing changed                |     2 |        |       |

The C program is one file, so clang only uses one thread; `lem` and `rustc` use all twelve. These
programs do the same work at `-r`, `-O2` and `opt-level=2`:

| ms                          |  lem | clang | rustc |
| --------------------------- | ---: | ----: | ----: |
| primes below 40 million     |  276 |   275 |   275 |
| product of matrices of f64  |  442 |   572 |   505 |
| five planets, 5 million steps | 285 |  268 |   287 |

All three use LLVM, so the differences are small, and one benchmark each does not make a language
faster than another.

## More

- [The language](doc/language.md)
- [How the compiler works](doc/how.md)
- [Decisions, and the measurements behind them](doc/decisions.md)
- [Contributing](CONTRIBUTING.md)

LEM has the [MIT License](LICENSE).
