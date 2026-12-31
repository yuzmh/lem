# Texts

On this page: what a `str` can do, how to read a number from it, and writing into a buffer.

A text is a `&str`; see [the tour](../tour/texts.md).

## Asking and finding

| Function                     | Result                                       |
| ---------------------------- | -------------------------------------------- |
| `len()`, `empty()`           | the bytes, and whether there are none        |
| `has(what)`                  | whether `what` is in it                      |
| `find(what)`                 | the byte where it begins, an `Option<usize>` |
| `starts(with)`, `ends(with)` | the ends                                     |
| `boundary(at)`               | whether a character begins at byte `at`      |

```rust
#[test]
fn finding() {
    let s = "key=value";

    assert!(s.has("=") && s.starts("key") && !s.ends("x"));
    same!(s.find("="), Some(3));
}
```

## Cutting

| Function                               | Result                                    |
| -------------------------------------- | ----------------------------------------- |
| `cut(at)`                              | what is before and after the first `at`   |
| `sub(from, to)`                        | the bytes from `from` to before `to`      |
| `trim()`, `trim_start()`, `trim_end()` | without white space                       |
| `strip_start(x)`, `strip_end(x)`       | without `x`, or `None` if it is not there |

```rust
#[test]
fn cutting() {
    same!("a=b".cut("="), Some(("a", "b")));
    same!("key=value".strip_start("key="), Some("value"));
    same!("  a b ".trim(), "a b");
    same!("hello".sub(1, 3), "el");
}
```

## Splitting

These are [generators](../tour/iter.md), so nothing is copied and no list is made.

| Function    | Gives                                     |
| ----------- | ----------------------------------------- |
| `split(at)` | the parts between `at`                    |
| `words()`   | the words, without the space between them |
| `chars()`   | the characters, as `u32`                  |
| `indices()` | pairs of byte position and character      |
| `bytes()`   | all bytes, as a `&[u8]`                   |
| `lines()`   | the lines; [from `std`](std.md#lines)     |

```rust
#[test]
fn words() {
    let mut n = 0;

    for w in "one two  three".words() {
        n += w.len();
    }

    assert!(n == 11);
}
```

## Numbers from texts

`parse::<T>()` gives an `Option`: `None` if the text is not such a value, or does not fit.

```rust
#[test]
fn read() {
    same!("42".parse::<u8>(), Some(42));
    same!("300".parse::<u8>(), None);
    same!("true".parse::<bool>(), Some(true));
    same!(u32::parse_base("ff", 16), Some(255));
}
```

Integers and `bool` come from `core`, floats from [`std`](std.md#floats).

## Bytes

A `u8` can tell what kind of character it is.

| Function                                    | Tells or does                    |
| ------------------------------------------- | -------------------------------- |
| `ascii digit alpha alnum lower upper space` | what it is                       |
| `lc()`, `uc()`                              | the lower or upper case          |
| `val(base)`                                 | its value as a digit of the base |

```rust
#[test]
fn bytes() {
    let c = 'a' as u8;

    assert!(c.alpha() && c.lower() && c.uc() == 'A');
    same!(('7' as u8).val(10), Some(7));
}
```

## Bytes that are a text

`core::utf8::check(bytes)` gives `Some` text if the bytes are UTF-8, and `None` if not.

```rust
use core::utf8;

#[test]
fn checked() {
    same!(utf8::check(&['h', 'i']), Some("hi"));
    same!(utf8::check(&[255]), None);
}
```

## Writing

`write!(&mut to, a, b)` writes all arguments, one behind the other, into anything that has the trait
`Write`. `writeln!` ends the line. A `Buf<N>` holds up to `N` bytes on the stack:

```rust
use core::fmt::Buf;

#[test]
fn written() {
    let mut to = Buf::<64>::new();

    write!(&mut to, "x = ", 255, ", ", true);
    same!(to.text(), "x = 255, true");
}
```

What does not fit is cut off, between two characters, and `to.cut()` says so. A [`Str`](str.md) is
a `Write` too, and grows. Your own `Write` has one function, `write(&mut self, text: &str)`.

Next: [Widths and digits](form.md).
