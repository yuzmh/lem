# std

On this page: printing, and floats as texts.

`std` is what a program also has on a system with a library for C, without a `use` or a line in
`cask.lem`. It adds functions to the types of [`core`](core.md).

| Names                                             | What they do                                      |
| ------------------------------------------------- | ------------------------------------------------- |
| `print! println! eprint! eprintln!`               | write to the output, or to that for errors        |
| `same! differ! dbg!`                              | [tests and looking](../tool/test.md)              |
| `input()`                                         | [reads a line](#input)                            |
| `std::fixed(x, 2)`                                | [a float with 2 digits](#floats) behind the point |
| `x.expect("why")`                                 | the value of an `Option` or `Result`              |
| `std::file`, `dir`, `path`                        | [files and folders](file.md)                      |
| `std::env`, `proc`, `time`, `rand`, `term`, `net` | [programs and the system](sys.md)                 |
| `std::flush()`                                    | sends what was printed                            |

## Printing

`println!` writes its arguments one behind the other and ends the line. A value of your own type
needs [`Debug`](../tour/derives.md).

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

This prints `at Point { x: 1, y: -2 }`. The library for C sends a line at a time to a terminal, and
larger parts to a file. A question without an end of the line needs `std::flush()`. A panic sends
what is left.

## Input

`input()` needs no `use`. It reads the next line of what is typed, without its end, and gives `None`
at the end of the input. It sends what was printed first, so a question shows before the answer.

```rust
use std::sys::Error;

fn main() -> Result<(), Error> {
    print!("name? ");

    if let Some(name) = input()? {
        println!("hello, ", &*name);
    }

    Ok(())
}
```

## Floats

A float is written as the shortest text that reads back as the same number, with an exponent below
0.0001 and from 1e21 on. An `f16` is written exactly, and an
`f80` or `f128` is rounded to an `f64` first. `f32` and `f64` can be read back:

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

For a fixed number of digits, print `std::fixed(x, n)`:

```rust
fn main() {
    println!(std::fixed(2.0 / 3.0, 2)); // 0.67
}
```

## expect

```rust
#[test]
fn expected() {
    let x: Option<u32> = Some(2);

    same!(x.expect("a number"), 2);
}
```

Without a value, it writes the text and ends the program. For a `Result`, it also writes the error.

## Without a library for C

On bare metal there is no `std`: no terminal, and no floats from texts. Write into a
[`Write`](text.md#writing) of your own with `write!`.

Next: [Files and folders](file.md).
