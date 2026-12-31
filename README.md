<div align="center">

<img src="doc/assets/slice.svg" alt="The logo of LEM, a slice of lemon" width="144">

# LEM

**A systems language that compiles fast, makes fast programs, and proves what it can.**

[![License](https://img.shields.io/badge/license-MIT-blue)](LICENSE)
[![Version 0.1](https://img.shields.io/badge/version-0.1-blue)](CHANGELOG.md)
[![C17](https://img.shields.io/badge/C-17-blue)](CONTRIBUTING.md)
[![LLVM 23](https://img.shields.io/badge/LLVM-23-blue)](doc/install.md)

[Install](doc/install.md) | [First program](doc/start.md) | [Tour](doc/tour/index.md) |
[Casks](doc/tool/cask.md) | [How it works](doc/how/stages.md) |
[Documentation](https://yuzmh.github.io/lem/)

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

This prints `Full costs 1999` and `Less(25) costs 1499`. `#[no_panic]` is a proof: nothing in
`price` can overflow or stop the program, because a `Percent` is never more than 100. Write
`Offer::Less(200)`, and the program does not compile: `this value does not fit its type`.

- **It compiles fast.** `lem check` needs no machine code, and builds keep what did not change.
- **Its programs are fast and small.** LLVM makes them, about as fast as those of clang and rustc.
- **It is safe.** Outside `#[unsafe]` code there is no freed memory, no index out of bounds, no
  overflow without notice and no value that changes while others read it. There is no collector.
- **It is one program.** `lem` builds, tests, measures and links, also for
  [other systems](doc/tool/target.md), and takes casks from Git.

## Is this not Rust?

It looks like Rust, and has its owners, borrows, traits and patterns. A Rust program does not
compile as it is. These are the main differences:

|            | Rust                        | LEM                                         |
| ---------- | --------------------------- | ------------------------------------------- |
| Lifetimes  | written where needed        | [none][returns]: read from the body         |
| Overflow   | wraps in release builds     | [checked in all builds][num]; `+%` wraps    |
| Conditions | `assert!` and comments      | [`where`, `#[pre]`, `#[post]`][cond]        |
| Panics     | any function may            | [`#[no_panic]`][eff] is a proof             |
| `unsafe`   | allows all of it            | [`mem`, `ffi` or `asm`][unsafe], one by one |
| Macros     | `macro_rules!`, proc macros | [functions][macros] from trees to trees     |
| Closures   | `move` where needed         | [no `move`][clos]: the body decides         |
| Tasks      | `async` and `await`         | [`yield`][tasks]; no executor comes with it |
| `core`     | tied to its compiler        | [a cask like others][core]                  |
| Linking    | another program             | in `lem`, with LLD                          |

[returns]: doc/tour/returns.md
[num]: doc/tour/numbers.md
[cond]: doc/tour/contracts.md
[eff]: doc/tour/effects.md
[unsafe]: doc/tour/unsafe.md
[macros]: doc/tour/macros.md
[clos]: doc/tour/closures.md
[tasks]: doc/tour/tasks.md
[core]: doc/cask/owncore.md

Having no lifetimes has a price. What a function borrows follows from its body, so a change there
can break its callers.

## No lifetimes

There is nothing to annotate. The compiler sees that the result borrows from `a` or `b`:

```rust
fn longest(a: &str, b: &str) -> &str {
    if a.len() > b.len() { a } else { b }
}

#[test]
fn borrows() {
    assert!(longest("lime", "lemon") == "lemon");
}
```

And it tells the callers. Here `b` is a text that is changed while the result is still in use:

```text
longest.em:12:7: error: `b` cannot change, because it is borrowed
   12 |     b += "ade";
      |       ^
longest.em:10:25: note: it is borrowed here, and the reference is still used later
   10 |     let r = longest(&a, &b);
      |                         ^
```

## Functions that pause

A function with `yield` gives one value after another, and needs no heap for it:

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
| only look for errors  |  **16** |    49 |   315 |
| debug build           |  **51** |   183 |   500 |
| optimized build       | **670** |  1660 |  2850 |

In [eight benchmarks](doc/tool/perf.md#measurements), optimized programs of LEM take 3 to 7 KB
without symbols. Seven run within 5 % of the same program in C built by clang, and one is 14 %
slower. All numbers are from a Ryzen 5 5500 with 12 threads, with clang 23.1.7 and rustc 1.101. The
C program of the first table is one file, so clang uses one thread there.

## Where it stands

Version 0.1.0 is the first one. The language of the [tour](doc/tour/index.md), the
[standard casks](doc/cask/index.md) and the [tool](doc/tool/index.md) work, and the examples of
the documentation run as tests.

It is young, and the language may still change. The casks have nothing for files, threads or the
network, so these come from C. There is no formatter, no language server and no registry of casks,
and the compiler runs on Linux only. [What LEM does not do yet](doc/limits.md) has the whole list.

## Try it

LEM is built from its source. [Install](doc/install.md) lists what it needs, such as LLVM 23. In
the folder of the source:

```sh
cmake --workflow --preset release
build/lem new hello
cd hello && ../build/lem run
```

[Contributions](CONTRIBUTING.md) are welcome.

[MIT](LICENSE)
