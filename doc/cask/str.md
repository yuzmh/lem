# Str

On this page: a text that grows.

A `&str` is a view of a text that exists. A `Str` owns its text on the heap, so it can grow.

```rust
use alloc::Str;

#[test]
fn grows() {
    let mut s = Str::from("a");

    s += " text";
    s.push('!');

    assert!(*s == *"a text!" && s.len() == 7);
}
```

`+=` adds a text, `push` one character. `*s` is the `str` in it, and every
[function of texts](text.md) works on `s`.

## format!

`format!` makes a `Str` of its arguments.

```rust
use alloc::format;

#[test]
fn formatted() {
    let t = format!("n = ", 5, ", ", true);

    assert!(*t == *"n = 5, true");
}
```

`writeln!(&mut s, x)` adds to one.

## Functions

| Function                 | What it does                          |
| ------------------------ | ------------------------------------- |
| `Str::new()`, `with(n)`  | an empty one, with room for `n` bytes |
| `Str::from(text)`        | a copy of a text                      |
| `Str::join(parts, ", ")` | the parts, with the text between them |
| `push(c)`                | adds one character                    |
| `trunc(n)`, `clear()`    | cuts off                              |

`join` takes a generator, or a reference to a list of texts.

```rust
use alloc::Str;

#[test]
fn joined() {
    let s = Str::join(&["a", "b", "c"], "/");

    assert!(*s == *"a/b/c");
}
```

## Borrowing a Str

A function that only reads takes `&str`, which a `&Str` becomes by itself:

```rust
use alloc::Str;

fn length(s: &str) -> usize {
    s.len()
}

#[test]
fn borrowed() {
    let name = Str::from("Ada");

    assert!(length(&name) == 3);
}
```

Next: [Map, Set and Deque](maps.md).
