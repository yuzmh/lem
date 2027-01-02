<div align="center">

<img src="doc/assets/slice.svg" alt="The logo of Melo, a slice of lemon" width="144">

# Melo

**A systems language that compiles fast, makes fast programs, and proves what it can.**

[![License](https://img.shields.io/badge/license-MIT-blue)](LICENSE)
[![Version 0.1](https://img.shields.io/badge/version-0.1-blue)](CHANGELOG.md)
[![LLVM 23](https://img.shields.io/badge/LLVM-23-blue)](doc/install.md)

[Install](doc/install.md) | [First program](doc/start.md) | [Tour](doc/tour/index.md) |
[Casks](doc/tool/cask.md) | [How it works](doc/how/stages.md) |
[Documentation](https://yuzmh.github.io/melo/)

</div>

```rust
type Percent = u8 where self <= 100;

struct Fruit {
    name: &str,
    cents: u32,
    off: Percent,
}

#[no_panic]
fn price(x: &Fruit) -> u64 {
    x.cents as u64 * (100 - x.off) as u64 / 100
}

fn cheaper(a: &Fruit, b: &Fruit) -> &Fruit {
    if price(a) < price(b) { a } else { b }
}

fn main() {
    let lime = Fruit { name: "lime", cents: 90, off: 0 };
    let lemon = Fruit { name: "lemon", cents: 120, off: 40 };
    let best = cheaper(&lime, &lemon);

    println!("{best.name} for {} cents", price(best));
}
```

This prints `lemon for 72 cents`. `#[no_panic]` is a demand: `price` only compiles because a
`Percent` is never more than 100. With a plain `u8`, it does not:

```text
fruit.me:11:27: error: nothing proves that an overflow never happens here, which `#[no_panic]` needs
   11 |     x.cents as u64 * (100 - x.off) as u64 / 100
      |                           ^
```

- **Nothing to annotate.** What a result borrows, as in `cheaper`, the compiler reads
  [in the body](doc/tour/returns.md). The price: a change there can break a caller.
- **Conditions are part of the language.** Types and functions [say what they
  need](doc/tour/contracts.md), and the compiler proves it or checks it.
- **Safe.** Outside `unsafe` code there is no freed memory, no index out of bounds and no overflow
  without notice. There is no collector.
- **For small systems too.** `core` needs no library and no heap, and a cask can [forbid
  floats, the heap or recursion](doc/tour/features.md).
- **One tool.** `melo` builds, tests, formats and measures, also for [other
  systems](doc/tool/target.md), and `melsp` helps [editors](doc/tool/editor.md).

## Fast to build, fast to run

| ms for 1000 functions | melo    | clang | rustc |
| --------------------- | ------- | ----- | ----- |
| only look for errors  | **26**  | 49    | 310   |
| unoptimized build     | **46**  | 173   | 468   |
| optimized build       | **484** | 1545  | 2681  |

In [eight benchmarks](doc/tool/perf.md#measurements), the programs take 3 to 9 KiB without symbols,
and run within 10 % of the C versions. Measured on a Ryzen 5 5500 with Melo built with ThinLTO,
clang 23.1.7 and rustc 1.101. The C program in the table is one file, so clang uses one thread.

## Proven rules for borrows

The rules that decide who may use a value, and when, have a [formal proof in
Lean 4](doc/how/proof.md). It is about the rules, and not yet about the code of the compiler that
follows them. Until then, a proven checker looks again at what the compiler found out, for the
functions in the tests that its model covers.

## Where it stands

Melo is at version 0.1.0, and its compiler is written in Melo. Before 1.0, the language may still
change, and [some things are missing](doc/limits.md), such as a registry of casks.

It is built from its source, and [needs LLVM 23](doc/install.md):

```sh
make -j
out/max/melo new hello
cd hello && ../out/max/melo run
```

[Contributions](CONTRIBUTING.md) are welcome. [MIT](LICENSE)
