# The terminal

On this page: whether there is a terminal, its size and its colors. They are in `std::term`.

Files are numbers here: 0 is the input, 1 the output and 2 that for errors.

| Function           | Result                                                                    |
| ------------------ | ------------------------------------------------------------------------- |
| `tty(file)`        | whether it is a terminal, and not a file or a pipe                        |
| `size()`           | the columns and rows of the terminal of the output, or `None`             |
| `color(text, how)` | a `Str` with the codes of ANSI around `text`, if the output is a terminal |

`how` is a `Style`: `Bold`, `Dim`, `Underline`, `Red`, `Green`, `Yellow`, `Blue`, `Magenta` or
`Cyan`. The text stays as it is if the output is no terminal, or if the environment has a
[`NO_COLOR`](https://no-color.org) that is not empty. On Windows, this also turns the colors of the
console on.

```rust
use std::term::{self, Style};

fn main() {
    println!(&*term::color("done", Style::Green));

    if let Some((columns, _)) = term::size() {
        println!(columns, " columns");
    }
}
```

`color` looks at the output, so what goes to `eprintln!` is better left without it unless both are
the same terminal.

WASI does not tell the size of a terminal.

Next: [Threads](thread.md).
