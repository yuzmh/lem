# The cask std

`std` is what a program also has on a system with a library for C, again without a `use` or a line
in `cask.lem`. It adds functions to the types of [`core`](core.md).

| Names                               | What they do                                 |
| ----------------------------------- | -------------------------------------------- |
| `print! println! eprint! eprintln!` | write to the output, or to that for errors   |
| `same! differ! dbg!`                | [tests](../tool/test.md#comparing), and help |

## The terminal

All that a macro gets is written one behind the other; `println!` ends the line. A value of your own
type needs `Debug`:

```rust
#[derive(Debug)]
struct Point {
    x: i32,
    y: i32,
}

fn main() {
    println!("at ", Point { x: 1, y: -2 });
}
```

The library for C sends a line at a time to a terminal, and larger parts to a file. A panic sends
what is left, and so does `std::flush()`, which a question without an end of the line needs. The
output for errors gets all at once.

## Floats

A float is written as the shortest text that reads back as the same number, with an exponent below
0.0001 and from 1e21 on. A few powers of two get one digit more. An `f16` is written exactly, and an
`f80` or `f128` is rounded to an `f64` first. An `f32` and an `f64` can be read:

```rust
use core::fmt::Buf;

#[test]
fn floats() {
    let mut to = Buf::<64>::new();

    write!(&mut to, 0.1 + 0.2, " ", 1e21);
    same!(to.text(), "0.30000000000000004 1e+21");
    same!("2.5e3".parse::<f64>(), Some(2500.0));
    same!("-inf".parse::<f32>(), Some(-f32::INF));
}
```

## Lines

`lines` is a [generator](gen.md) of the lines of a text, without their ends:

```rust
#[test]
fn lines() {
    let mut all = "one\r\ntwo\n".lines();

    same!(all.next(), Some("one"));
    same!(all.next(), Some("two"));
    same!(all.next(), None);
}
```

[Sorting](core.md#slices) and the other parts of texts are in `core`.

## Values that have to be there

`x.expect("why")` is like `get()`, and says why if there is no value, for an `Option` and a
`Result`.

## Without a library for C

On bare metal, `std` is not there: there is no terminal, floats cannot be written or read, and there
is no `lines`. Write to a `Write` of your own with `write!`.
