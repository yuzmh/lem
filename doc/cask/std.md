# std

`std` is what a program has on a system with a library for C, without a `use` or a line in
`cask.melo`. It adds printing, checks and floats to the types of [`core`](core.md), and has the
modules to work with the system.

```rust
fn main() {
    println!("2 + 2 = ", 2 + 2);
}
```

This prints:

```text
2 + 2 = 4
```

## What is always there

| Names                               | What they do                                 | Page                      |
| ----------------------------------- | -------------------------------------------- | ------------------------- |
| `print! println! eprint! eprintln!` | write to the output, or to that for errors   | [Input and output](io.md) |
| `input()`, `flush()`                | read a line, send what was printed           | [Input and output](io.md) |
| `same! differ! dbg!`                | checks in tests, and looking at a value      | [Tests](../tool/test.md)  |
| `x.expect("why")`                   | the value of an `Option` or `Result`, or end | below                     |
| `std::fixed(x, 2)`                  | a float with 2 digits behind the point       | [Floats](floats.md)       |
| `Out::new(1)`                       | a `Write` to the output, 2 for errors        | [Input and output](io.md) |
| `std::Error`                        | why a call of the system failed              | [os](os.md#errors)        |

## Modules

| Module                     | Page                  |
| -------------------------- | --------------------- |
| `std::io`, `std::file`     | [Files](file.md)      |
| `std::dir`, `std::path`    | [Folders](dir.md)     |
| `std::env`, `std::proc`    | [Programs](proc.md)   |
| `std::time`, `std::rand`   | [Time](time.md)       |
| `std::term`, `std::net`    | [The network](net.md) |
| `std::thread`, `std::sync` | [Threads](thread.md)  |
| `std::math`                | [Math](math.md)       |

## expect

`expect` gives the value of an `Option` or a `Result`. Without one, it writes the text, and for a
`Result` also the error, and ends the program. Use it where a failure is a bug, and `?` elsewhere.

```rust
#[test]
fn expected() {
    let x: Option<u32> = Some(2);

    same!(x.expect("a number"), 2);
}
```

| Function         | Gives   | Ends the program when |
| ---------------- | ------- | --------------------- |
| `Option::expect` | the `T` | the value is `None`   |
| `Result::expect` | the `T` | the value is an `Err` |

`same!(a, b)` ends the program if the two differ and shows both, `differ!(a, b)` if they are equal,
and `dbg!(x)` shows `x` on the error output and gives it back.

## Without a library for C

On bare metal there is no `std`: no terminal and no floats from texts. Write into a
[`Write`](text.md#writing) of your own with `write!`.

Next: [Input and output](io.md).
