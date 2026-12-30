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
    if low < high && high <= a.len() {
        a[low + (high - low) / 2]
    } else {
        0
    }
}

#[test]
fn works() {
    let p: Percent = 40;

    assert!(div(144, 3) == 48);
    assert!(middle(&[1, 2, 3], 0, 3) == 2 && p < 50);
}
```

The [quick start](start.md) explains this step by step.

This is version 0.2. The language is not stable yet, and all of it may still change. A program has
the cask [`core`](language/core.md), and [`alloc`](language/alloc.md) for lists and texts. There are
no functions for files, threads or the network yet; take them from C.

## Where to go next

| You want to                            | Read                                        |
| -------------------------------------- | ------------------------------------------- |
| install LEM                            | [Install](install.md)                       |
| see the main features in ten minutes   | [Quick start](start.md)                     |
| learn the language                     | [Language guide](language/index.md)         |
| copy a complete program                | [Cookbook](language/cookbook.md)            |
| look up a word, a type or an attribute | [Language reference](language/reference.md) |
| know the command `lem`                 | [The command](tool/index.md)                |
| build for another computer             | [Targets](tool/targets.md)                  |
| write your own derive                  | [Macros and derives](language/macros.md)    |
| know what happens to a program         | [How it works](how/pipeline.md)             |
| know what LEM cannot do                | [Limits and FAQ](faq.md)                    |
