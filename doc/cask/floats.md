# Floats

How floats are written and read.

```rust
fn main() {
    println!(0.1 + 0.2, " ", 1e21, " ", std::fixed(2.0 / 3.0, 2));
}
```

```text
0.30000000000000004 1e+21 0.67
```

## Writing

A float is written as the shortest text that reads back as the same number, with an exponent below
0.0001 and from 1e21 on. An `f16` is written exactly, and an `f80` or `f128` is rounded to an `f64`
first.

`std::fixed(x, n)` writes `n` digits behind the point, rounded, with `n` at most 60. It takes any
number that converts to an `f64`, and gives a `Fixed` that prints.

## Reading

`parse` reads an `f32` or `f64`, with an exponent, `inf` and `nan`:

```rust
use core::fmt::Buf;

#[test]
fn floats() {
    let mut to = Buf::<64>::new();

    write!(&mut to, 0.1 + 0.2);
    same!(to.text(), "0.30000000000000004");
    same!("2.5e3".parse::<f64>(), Some(2500.0));
    same!("-inf".parse::<f32>(), Some(-f32::INF));
    assert!("1,5".parse::<f64>().none());
}
```

`core` writes floats by itself; reading them and `fixed` come from the library for C, through
[`os`](os.md), so they need `std`.

Next: [Threads](thread.md).
