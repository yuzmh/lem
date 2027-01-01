<div align="center">

<img src="doc/assets/slice.svg" alt="The logo of Melo, a slice of lemon" width="144">

# Melo

**A systems language that compiles fast, makes fast programs, and proves what it can.**

[![License](https://img.shields.io/badge/license-MIT-blue)](LICENSE)
[![Version 0.1](https://img.shields.io/badge/version-0.1-blue)](CHANGELOG.md)
[![C17](https://img.shields.io/badge/C-17-blue)](CONTRIBUTING.md)
[![LLVM 23](https://img.shields.io/badge/LLVM-23-blue)](doc/install.md)

[Install](doc/install.md) | [First program](doc/start.md) | [Tour](doc/tour/index.md) |
[Casks](doc/tool/cask.md) | [How it works](doc/how/stages.md) |
[Documentation](https://yuzmh.github.io/melo/)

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

This prints `Full costs 1999` and `Less(25) costs 1499`. `#[no_panic]` is a demand: this only
compiles because the compiler can prove that nothing in `price` overflows or ends the program. It
can, as a `Percent` is never more than 100. With `Less(u8)` the proof fails, and `Offer::Less(200)`
does not fit its type. Both are errors.

- **It compiles fast.** `melo check` needs no machine code, and builds keep what did not change.
- **Its programs are fast and small.** LLVM makes them, about as fast as those of clang and rustc.
- **It is safe.** Outside `#[unsafe]` code there is no freed memory, no index out of bounds, no
  overflow without notice and no value that changes while others read it. There is no collector.
- **Its rules for borrows are proven**, in [Lean 4](#proven-rules-for-borrows).
- **It is one program.** `melo` builds, tests, measures and links, also for
  [other systems](doc/tool/target.md), and takes casks from Git.

## Is this not Rust?

It looks like Rust, and has its owners, borrows, traits and patterns. The idea is another one: **few
parts, and the compiler finds out the rest.** What it can read in the code, nobody writes down. What
it cannot know, such as what a function needs, is written as a condition, and the compiler tries to
prove it.

|                       | Rust                             | Melo                                 |
| --------------------- | -------------------------------- | ------------------------------------ |
| What a result borrows | lifetimes, where rules need help | [read from the body][returns]        |
| What a closure takes  | read from the body, or `move`    | [read from the body][clos]           |
| What a function needs | `assert!` and comments           | [`where`, `#[pre]`, `#[post]`][cond] |
| "This cannot panic"   | a comment, or other tools        | [`#[no_panic]`][eff], or an error    |
| Macros                | `macro_rules!` and proc macros   | [one kind: functions][macros]        |
| Functions that pause  | `async`, `await` and an executor | [`yield`][tasks]                     |
| Unsafe code           | `unsafe` allows all of it        | [`mem`, `ffi` or `asm`][unsafe]      |
| `core`                | belongs to its compiler          | [a cask that you can replace][core]  |
| Rules for borrows     | proven by others, for models     | [proven here][proof], with a checker |

This has a price, too: a change in the body of a function can change what it borrows, and so break a
caller. A lifetime in its head would have told.

[returns]: doc/tour/returns.md
[cond]: doc/tour/contracts.md
[eff]: doc/tour/effects.md
[unsafe]: doc/tour/unsafe.md
[macros]: doc/tour/macros.md
[clos]: doc/tour/closures.md
[tasks]: doc/tour/tasks.md
[core]: doc/cask/owncore.md
[proof]: doc/how/proof.md

## No lifetimes

There is nothing to annotate. The compiler reads in the body that the result borrows from `a` or
`b`:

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
longest.me:12:7: error: `b` cannot change, because it is borrowed
   12 |     b += "ade";
      |       ^
longest.me:10:25: note: it is borrowed here, and the reference is still used later
   10 |     let r = longest(&a, &b);
      |                         ^
```

[What functions return](doc/tour/returns.md) explains how this works, and what it means for a
library.

## Proven rules for borrows

The rules that decide who may use a value, and when, have a formal proof in
[Lean 4](proof/README.md). It is about a small checker: in a function that this one accepts, no
reference is used after its value changed or was moved, and nothing is read that has no value.

The proof is about the rules. The check inside `melo` is written in C, and that code is not proven
yet, which is planned. Until then the two work together: `melo check -p` writes down what the
compiler found out about each function, and the proven checker looks at it again. The tests do so
for each change, and it accepts all 2500 functions in them that its model covers. [The proof for
borrows](doc/how/proof.md) says which ones those are.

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

| ms for 1000 functions | melo    | clang | rustc |
| --------------------- | ------- | ----- | ----- |
| only look for errors  | **17**  | 48    | 319   |
| debug build           | **39**  | 175   | 487   |
| optimized build       | **560** | 1565  | 2816  |

Builds begin with an empty cache. The standard casks come checked and optimized, and are not read
again.

In [eight benchmarks](doc/tool/perf.md#measurements), optimized programs of Melo take 3 to 7 KB
without symbols, and run within 7 % of the same program in C built by clang. All numbers are from a
Ryzen 5 5500 with 12 threads, with clang 23.1.7 and rustc 1.101. The C program of the first table is
one file, so clang uses one thread there.

## Where it stands

Melo is at version 0.1.0. The language of the [tour](doc/tour/index.md), the
[standard casks](doc/cask/index.md) and the [tool](doc/tool/index.md) work. Each change is tested on
Linux, macOS, Windows and FreeBSD, and the examples of the documentation run as tests.

Before 1.0, the language may still change. A formatter, a language server and a registry of casks do
not exist yet. [What Melo does not do yet](doc/limits.md) has the whole list.

## Try it

Melo is built from its source. [Install](doc/install.md) lists what it needs, such as LLVM 23. In
the folder of the source:

```sh
cmake --workflow --preset release
build/melo new hello
cd hello && ../build/melo run
```

[Contributions](CONTRIBUTING.md) are welcome.

[MIT](LICENSE)
