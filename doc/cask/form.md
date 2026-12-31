# Widths and digits

On this page: how to line values up, and how to write numbers in another base.

`println!` writes its arguments one behind the other. To write one in another way, wrap it in a
function of `core::form`:

| Function                            | Writes                                                         |
| ----------------------------------- | -------------------------------------------------------------- |
| `right(x, n)`                       | `x` with spaces before it, so that it has `n` characters       |
| `left(x, n)`                        | the same with spaces behind it                                 |
| `center(x, n)`                      | the same with spaces on both sides                             |
| `hex(x)`, `bin(x)`                  | an integer in base 16 or 2, as it is in memory                 |
| `digits(x, base, n)`                | an integer in base 2 to 36, with zeros for at least `n` digits |
| [`std::fixed(x, n)`](std.md#floats) | a float with `n` digits behind the point                       |

```rust
use core::form::{digits, hex, left, right};

fn main() {
    println!("0x", hex(48879)); // 0xbeef
    println!(digits(7, 10, 3)); // 007

    for (name, price) in &[("tea", 2.5), ("coffee", 13.25)] {
        println!(left(*name, 8), right(std::fixed(*price, 2), 6));
    }
}
```

The loop prints a table:

```text
tea       2.50
coffee   13.25
```

They work wherever a value is written, as in `write!` and `format!`, and one can stand in another.
A longer value is never cut off.

A type of your own can do the same: write a struct that holds the value, and its
[`Debug`](../tour/derives.md).

Next: [Numbers](num.md).
