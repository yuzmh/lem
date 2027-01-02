# Str

A text that grows, on the heap. It is in `alloc`.

```rust
use alloc::Str;

#[test]
fn grows() {
    let mut s = Str::from("a");

    s += " text";
    s.push('!');
    assert!(s == "a text!" && s.len() == 7);
}
```

A `&str` is a view of a text that exists; a `Str` owns its text. `*s` is the `str` in it, and every
[function of texts](text.md) works on a `Str`: `find`, `rfind`, `split`, `trim`, `lines`, `cut`,
`rcut`, `parse` and more. A text is UTF-8, and positions are bytes.

A `Str` becomes a `&str` where one is wanted, as in `let x: &str = &s`, and it compares with one:
`s == "a"`, `s < "b"` and `match &s { "a" => 1, _ => 2 }`. The text stands on the right. `&*s` is
the `&str` where nothing tells what is wanted.

## Making one

| Function                | What it makes                                   |
| ----------------------- | ----------------------------------------------- |
| `Str::new()`, `with(n)` | an empty one, with room for `n` bytes           |
| `Str::from(text)`       | a copy of a text                                |
| `Str::check(bytes)`     | the text of a `Vec<u8>`, or `None` if not UTF-8 |
| `Str::lossy(bytes)`     | the same, with `U+FFFD` for wrong bytes         |
| `Str::join(parts, sep)` | the parts with the text between them            |
| `fmt!("{a}")`           | a [text with holes](form.md)                    |

```rust
use alloc::{fmt, Str};

fn main() {
    println!("{}", fmt!("n = {}, {}", 5, true));
    println!("{}", Str::join(&["a", "b", "c"], "/"));
}
```

```text
n = 5, true
a/b/c
```

`write!(&mut s, x)` and `writeln!` add to one.

## Changing

| Function              | What it does                                |
| --------------------- | ------------------------------------------- |
| `s += text`           | adds a text                                 |
| `push(c)`, `pop()`    | adds a character, or takes the last         |
| `replace_range(i, j, text)` | replaces bytes `i..j` at character boundaries |
| `insert(at, text)`    | puts a text before the byte `at`            |
| `remove(at)`          | takes the character that begins at `at`     |
| `drain(from, to)`     | takes a part out, and returns it as a `Str` |
| `trunc(n)`, `clear()` | cuts off                                    |

## Copies

With `std`, borrowed text also has `replace`. For example, `"apple".replace("p", "b")` makes
a new `Str` containing `abble`. The text to look for must have at least one byte.

| Function             | What it returns                          |
| -------------------- | ---------------------------------------- |
| `replace(old, new)`  | with `new` in place of each `old`        |
| `repeat(n)`          | the text `n` times                       |
| `upper()`, `lower()` | with the letters of ASCII large or small |

```rust
use alloc::Str;

fn main() {
    let mut s = Str::from("Hello wörld");

    s.insert(5, ",");
    println!("{}", s.replace("l", "L"));
    println!("{}", s.upper());
    println!("{} {s}", s.pop());
}
```

```text
HeLLo, wörLd
HELLO, WöRLD
Some(100) Hello, wörl
```

`upper` and `lower` only change `a` to `z`; other characters stay as they are. A character is a
number, its code point, so `pop` gives `100` for `d`.

## Costs and mistakes

`push`, `pop` and `+=` cost the bytes that they add; `insert` and `remove` move what is behind. A
position in the middle of a character ends the program: `find` and `boundary` give good ones.

A function that only reads takes `&str`, which a `&Str` becomes by itself:

```rust
use alloc::Str;

fn length(s: &str) -> usize {
    s.len()
}

#[test]
fn borrowed() {
    let name = Str::from("Ada");

    same!(length(&name), 3);
}
```

Next: [Maps and sets](maps.md).
