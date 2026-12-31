<div align="center">

<img src="doc/assets/logo.svg" alt="The logo of LEM, a lemon" width="144">

# LEM

**A systems language that compiles fast, makes fast programs, and proves what it can.**

[![License](https://img.shields.io/badge/license-MIT-blue)](LICENSE)
[![Version 0.1](https://img.shields.io/badge/version-0.1-blue)](CHANGELOG.md)
[![C17](https://img.shields.io/badge/C-17-blue)](CONTRIBUTING.md)
[![LLVM 23](https://img.shields.io/badge/LLVM-23-blue)](doc/install.md)

[Install](doc/install.md) | [First program](doc/start.md) | [Tour](doc/tour/index.md) |
[Casks](doc/tool/cask.md) | [How it works](doc/how/stages.md)

</div>

```rust
type Percent = u8 where self <= 100;

#[derive(Clone, Debug)]
enum Offer {
    Full,
    Less(Percent),
}

#[no_panic]
fn price(cents: u32, offer: &Offer) -> u32 {
    match offer {
        Full => cents,
        Less(p) => (cents as u64 * (100 - *p) as u64 / 100) as u32,
    }
}

fn main() {
    let offers = [Offer::Full, Offer::Less(25)];

    for o in &offers {
        println!(o, " costs ", price(1999, o));
    }
}
```


`#[no_panic]` is a proof: nothing in `price` can overflow or stop the program, because a `Percent`
is never more than 100. Write 200 there, and this does not compile.

- **It compiles fast.** 1000 functions are checked in 16 ms and built in 51 ms.
- **Its programs are fast.** They are about as fast as those of clang and rustc, and take 3 to 7 KB.
- **It is safe.** No freed memory, no index that is out of bounds, no overflow without notice, no
  value that changes while others read it, and no collector.
- **It is one program.** `lem` builds, tests, measures and links, for all processors of LLVM, and
  starts no other program to do so.

## Is this not Rust?

It looks like Rust, and has its owners, borrows, traits and patterns. These are the differences:

|                  | Rust                                        | LEM                                                                                        |
| ---------------- | ------------------------------------------- | ------------------------------------------------------------------------------------------ |
| Lifetimes        | written where they cannot be left out       | [none](doc/tour/returns.md): the compiler reads what a function returns, and tells callers |
| Overflow         | checked in debug builds, wraps in others    | checked in all builds; [`+%`](doc/tour/numbers.md) wraps, and needs no `wrapping_add`      |
| Conditions       | comments and `assert!`                      | [`where`, `#[pre]`, `#[post]`, `#[inv]`](doc/tour/contracts.md): proven, or checked        |
| Panics           | any function may                            | `#[no_panic]` is a proof, as are [`#[pure]` and `#[no_alloc]`](doc/tour/effects.md)        |
| `unsafe`         | allows all of it at once                    | [`#[unsafe(mem)]`, `ffi` or `asm`](doc/tour/unsafe.md): one thing at a time                |
| Macros           | `macro_rules!`, and crates that make tokens | [functions](doc/tour/macros.md) in LEM that take trees and return trees                    |
| Closures         | `move` where it is needed                   | no `move`: it [follows](doc/tour/closures.md) from the body                                |
| Tasks            | `async`, `await` and `Pin`                  | [`yield`](doc/tour/tasks.md), for values and for tasks                                     |
| The core library | tied to its compiler                        | [a cask like others](doc/cask/owncore.md): attributes say what is for `+`, `for` or `?`    |
| The linker       | another program, and often a compiler for C | in `lem`, as are the code generators                                                       |

There is a price. What a function borrows is a part of its body, so a change there can break its
callers. And LEM is young: it has no files, threads or network of its own, no registry of casks, and
few users to ask.

## No lifetimes

There is nothing to annotate. The callers know that the result borrows from `a` and `b`:

```rust
fn longest(a: &str, b: &str) -> &str {
    if a.len() > b.len() {
        a
    } else {
        b
    }
}

#[test]
fn borrows() {
    assert!(longest("lime", "lemon") == "lemon");
}
```

## Conditions that hold

What must be true is proven while you compile. What cannot be proven is checked when it runs, and
never just believed:

```rust
#[pre(low <= high && high <= a.len())]
#[post(result <= high - low)]
fn zeros(a: &[u8], low: usize, high: usize) -> usize {
    let mut n = 0usize;

    for x in &a[low..high] {
        if *x == 0 {
            n += 1;
        }
    }

    n
}

#[test]
fn counts() {
    assert!(zeros(&[0, 1, 0, 0], 1, 4) == 2);
}
```

## Macros are functions

They are hygienic, run in the compiler, and are written in LEM:

```rust
macro most(list: [Expr]) -> Expr {
    let mut all = quote { 0 };

    for x in list {
        let x = *x;

        all = quote { { let a = $x; let b = $all; if a > b { a } else { b } } };
    }

    all
}

#[test]
fn picks() {
    assert!(most!(3, 9, 4) == 9);
}
```

## Functions that pause

A function with `yield` gives one value after another, and takes no memory from the heap:

```rust
fn fibonacci() -> impl Iter<u64> {
    let mut a = 0u64;
    let mut b = 1u64;

    loop {
        yield a;

        let next = a + b;

        a = b;
        b = next;
    }
}

#[test]
fn stops() {
    let mut sum = 0u64;

    for x in fibonacci() {
        if x > 50 {
            break;
        }

        sum += x;
    }

    assert!(sum == 88);
}
```

## Fast to build, fast to run

| ms for 1000 functions |     lem | clang | rustc |
| --------------------- | ------: | ----: | ----: |
| check                 |  **16** |    49 |   315 |
| debug build           |  **51** |   183 |   500 |
| optimized build       | **670** |  1660 |  2850 |

Seven of eight [benchmarks](doc/tool/perf.md#measurements) run within some 5 % of the same program
in C. A cask has one short file, and `lem add` puts more casks into it:

```ini
# cask.lem
[cask]
name = shop
version = 0.1.0

[dep]
json = https://example.org/json.git v1.2.0

[profile max]
cpu = x86-64-v3
```

## Try it

LEM is built from its source, on Linux. [Install](doc/install.md) lists what it needs.

```sh
cmake --workflow --preset release
build/lem new hello
cd hello && ../build/lem run
```

Version 0.1 is young: the language may still change, and has no files, threads or network of its own
yet. [Contributions](CONTRIBUTING.md) are welcome.

[MIT](LICENSE)
