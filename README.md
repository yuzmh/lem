<div align="center">

<img src="doc/assets/logo.svg" alt="The logo of LEM, a lime cut in half" width="144">

# LEM

**A systems language that proves what it can, and checks the rest.**

[![License](https://img.shields.io/badge/license-MIT-blue)](LICENSE)
[![Version 0.2](https://img.shields.io/badge/version-0.2-blue)](CHANGELOG.md)
[![C17](https://img.shields.io/badge/C-17-blue)](CONTRIBUTING.md)
[![LLVM 23](https://img.shields.io/badge/LLVM-23-blue)](doc/install.md)

[Install](doc/install.md) | [Quick start](doc/start.md) | [Language](doc/lang/index.md) |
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
is never more than 100. Write 200 there, and this does not compile. No lifetimes, no collector, and
no overflow without notice.

## Borrow without lifetimes

The compiler reads what a function returns, and tells the callers. There is nothing to annotate:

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

## Say what must be true

Conditions are proven while you compile. What cannot be proven is checked when it runs, and never
just believed:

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

## Write macros as functions

A macro takes trees and returns trees. It is hygienic, runs in the compiler, and is written in LEM:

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

## Pause a function

A `gen` gives one value after another, and takes no memory from the heap. Tasks are made of the
same:

```rust
fn fibonacci() -> gen<u64> {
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

## Make the language yours

Operators, loops, `?` and the allocator are not hidden in the compiler. An attribute says what a
declaration is for, so a program can have its own `core`:

```rust
#[derive(Copy, Equal, Debug)]
struct Money {
    cents: i64,
}

impl Add for Money {
    fn add(self, other: Money) -> Money {
        Money {
            cents: self.cents + other.cents,
        }
    }
}

impl Order for Money {
    fn order(&self, other: &Money) -> Ordering {
        self.cents <=> other.cents
    }
}

#[test]
fn adds() {
    let a = Money { cents: 250 } + Money { cents: 50 };

    assert!(a > Money { cents: 299 });
}
```

## Build in milliseconds

One command builds, runs, tests and measures. It has a cache, workspaces and LTO, knows all targets
of LLVM, and needs no other program to build:

```ini
# cask.lem
[cask]
name = shop
version = 0.1.0

[dep]
json = https://example.org/json.git v1.2.0

[profile fast]
cpu = x86-64-v3
```

| ms for 1000 functions |     lem | clang | rustc |
| --------------------- | ------: | ----: | ----: |
| check                 |  **17** |    47 |   299 |
| debug build           |  **56** |   178 |   485 |
| optimized build       | **299** |  1723 |  2490 |

The programs are about as fast as those of clang, within some 5 % in seven of eight
[benchmarks](doc/tool/perf.md#measurements), and take 3 to 8 KB.

## Try it

LEM is built from its source, on Linux. [Install](doc/install.md) lists what it needs.

```sh
cmake --workflow --preset release
build/lem new hello
cd hello && ../build/lem run
```

Version 0.2 is young: the language may still change, and has no files, threads or network of its own
yet. [Contributions](CONTRIBUTING.md) are welcome.

[MIT](LICENSE)
