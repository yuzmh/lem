# LEM

LEM is a systems language that compiles to native code. It is for programs that have to be fast and
must not go wrong in the usual ways: reading freed memory, using an index that is out of bounds, or
overflowing without notice. There is no collector, and there are no lifetimes to write.

Here is a program that is complete:

```rust
type Percent = u8 where self <= 100;

fn discount(cents: u32, p: Percent) -> u32 {
    (cents as u64 * (100 - p) as u64 / 100) as u32
}

fn main() {
    println!(discount(2000, 25));
}
```

`Percent` is a `u8` that is never above 100, so `100 - p` cannot go below zero. The compiler knows
this, and the program prints `1500`. Writing `discount(2000, 200)` is an error before the program
ever runs.

Version 0.1 is young. The language may still change, and much is missing:
[What LEM does not do yet](limits.md) says it plainly.

## Where to begin

| You want to                            | Read                            |
| -------------------------------------- | ------------------------------- |
| install LEM                            | [Install](install.md)           |
| write and run your first program       | [First program](start.md)       |
| learn the language from the beginning  | [Tour](tour/index.md)           |
| find the functions of lists and texts  | [Standard casks](cask/index.md) |
| read a complete program, step by step  | [Cookbook](cook/index.md)       |
| use the command `lem`                  | [Tools](tool/index.md)          |
| look up a word, an attribute or a flag | [Reference](ref/index.md)       |
| know what happens to a program         | [Internals](how/stages.md)      |

If you know Rust, much will look familiar. The [FAQ](faq.md) lists the differences.
