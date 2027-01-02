# Texts with holes

On this page: what stands between the braces of `println!`, `fmt!` and alike, to line values up or
to write numbers in another way.

A hole is `{}` for the next value, or `{name}` for a variable. Behind a `:` it says how:

| Hole                      | Writes                                                            |
| ------------------------- | ----------------------------------------------------------------- |
| `{}`                      | the next value behind the text                                    |
| `{x}`, `{p.at.0}`         | a variable, or a field of one                                     |
| `{:8}`                    | at least 8 characters: numbers on the right, all else on the left |
| `{:<8}`, `{:^8}`, `{:>8}` | the same on the left, in the middle, or on the right              |
| `{:08}`                   | a number with zeros before it, behind its sign                    |
| `{:.2}`                   | a [float](floats.md) with 2 digits behind the point               |
| `{:x}`, `{:b}`, `{:o}`    | an integer in base 16, 2 or 8, as it is in memory                 |
| `{:?}`                    | texts in quotes, also those inside of the value                   |
| `{:>width$}`, `{:.n$}`    | a variable in place of a number                                   |
| `{{`, `}}`                | a brace                                                           |

These go together in this order: `{price:>8.2}` or `{:04x}`.

```rust
fn main() {
    println!("0x{:x}", 48879); // 0xbeef
    println!("{:03}", 7); // 007
    println!("{:?}", ["a", "b\n"]); // ["a", "b\n"]

    for (name, price) in &[("tea", 2.5), ("coffee", 13.25)] {
        println!("{name:<8}{price:>6.2}");
    }
}
```

The loop prints a table:

```text
tea       2.50
coffee   13.25
```

A longer value is never cut off. The compiler reads the text, so a wrong hole is an error, and
nothing looks at it when the program runs:

```melo
fn main() {
    println!("{} of {}", 3); // error: there are more holes than values
}
```

A hole can also call methods without arguments, as in `println!("{a.len()}")`. For an expression
such as `a + b`, write `println!("{}", a + b)`.

## Where they work

| Macro                         | What it does with the text                                  |
| ----------------------------- | ----------------------------------------------------------- |
| `print!`, `println!`          | [writes](io.md) it, and ends the line                       |
| `eprint!`, `eprintln!`        | the same for errors                                         |
| `fmt!`                        | makes a [`Str`](str.md)                                     |
| `write!(to, ...)`, `writeln!` | adds it to anything with [`Write`](text.md#writing)         |
| `panic!`, `assert!(c, ...)`   | ends the program with it; made only then, and needs no heap |

Your own macro can do the same: `core::form::form(all, end)` returns the code that writes the
arguments `all` to a `to`.

Next: [Numbers](num.md).
