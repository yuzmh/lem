# The terminal

Ask whether there is a terminal, and use its colors, size and cursor. They are in `std::term`.

```rust
use std::term::{self, Style};

fn main() {
    println!("{}", term::style("done", Style::Green));
}
```

In a terminal, `done` is green. In a file or a pipe it is plain.

## Functions

| Function           | Result                                                           |
| ------------------ | ---------------------------------------------------------------- |
| `tty(file)`        | whether it is a terminal; 0 is the input, 1 the output, 2 errors |
| `size()`           | columns and rows of the output, or `None`                        |
| `style(text, how)` | a `Str` with codes around `text`, if the output is a terminal    |
| `clear()`          | empties the screen and puts the cursor at the top                |
| `clear_line()`     | empties the line and goes to its start                           |
| `cursor(x, y)`     | puts the cursor at column `x`, row `y`, both from 0              |
| `show_cursor(on)`  | shows or hides it; show it again before the end                  |

`how` is a `Style`: `Bold`, `Dim`, `Italic`, `Underline`, `Red`, `Green`, `Yellow`, `Blue`,
`Magenta` or `Cyan`. The text stays as it is if the output is no terminal, or if the environment
has a [`NO_COLOR`](https://no-color.org) that is not empty. The other functions write nothing
there.

```rust
use std::term;

fn main() {
    if let Some((columns, _)) = term::size() {
        println!("{columns} columns");
    }

    for i in 0..3 {
        term::clear_line();
        print!("step {i}");
    }

    println!();
}
```

`style` looks at the output, so what goes to `eprintln!` is better left without it unless both are
the same terminal.

## Systems

On Windows, these functions turn the codes of the console on. WASI does not tell the size of a
terminal.

Next: [The network](net.md).
