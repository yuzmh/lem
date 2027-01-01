# Texts and tuples

On this page: texts, and groups of values of different types.

## Texts

A text in quotes has the type `&str`: bytes in UTF-8, with a known length. There is no zero at the
end.

```rust
#[test]
fn texts() {
    let s = "h\u{e9}llo";

    assert!(s.len() == 6 && s == "h\u{e9}llo");
}
```

`len` counts bytes, not characters: `\u{e9}` takes two.

The escapes are `\n`, `\t`, `\r`, `\0`, `\\`, `\"`, `\'`, `\x41` for one byte, and `\u{e9}` for a
character. A raw text `r"a\b"` has no escapes, and `r#"say "hi""#` can hold quotes.

## Characters of a text

A text has no index, since a character can take several bytes:

```melo
fn main() {
    let s = "hello";

    println!("{}", s[0]); // error: `str` has no elements
}
```

Ask for what you want: `bytes` for the bytes, `chars` for the characters. `b'a'` is one byte, a
`u8`, and `s[a..b]` a part of the text. Where it begins and ends counts in bytes, and has to be
between two characters:

```rust
#[test]
fn parts() {
    let s = "ab";
    let mut sum = 0;

    for c in s.chars() {
        sum += c;
    }

    assert!(s.bytes()[0] == b'a' && sum == 'a' + 'b');
    assert!(&"hello"[1..3] == "el" && "hello"[3..].len() == 2);
}
```

`chars` gives each character as its number, a `u32`. There are many more functions on the page of
[texts](../cask/text.md), and [`Str`](../cask/str.md) is a text that grows.

## Printing

`println!` writes a text and ends the line; `print!` does not end it. A value takes the place of
each `{}`, and `{name}` is a variable:

```rust
fn main() {
    let name = "Melo";

    println!("name: {name}, bytes: {}, {}", name.len(), [1, 2]);
}
```

This prints `name: Melo, bytes: 4, [1, 2]`. Numbers, `bool`, texts, arrays and tuples can all be
printed. Your own types need [`Debug`](derives.md). A hole can also say how many characters or
digits it has, such as `{price:>8.2}`: see [texts with holes](../cask/form.md).

`eprint!` and `eprintln!` write to the output for errors, and `fmt!` makes a
[`Str`](../cask/str.md).

## Tuples

A tuple is a group of values of any types. It is handy for returning two things at once.

```rust
fn divide(a: u32, b: u32) -> (u32, u32) {
    (a / b, a % b)
}

#[test]
fn both() {
    let (whole, rest) = divide(17, 5);

    assert!(whole == 3 && rest == 2);
}
```

`let (whole, rest)` takes the tuple apart into two names.

## Parts of a tuple

`.0`, `.1` and so on name the parts.

```rust
#[test]
fn numbered() {
    let t = (5, "five", (1, 2));

    assert!(t.0 == 5 && t.1 == "five" && (t.2).1 == 2);
}
```

Write `(t.2).1` for a part of a part, since `2.1` alone would be read as a number. If the parts need
names that say what they are, make a [struct](structs.md).

Next: [Structs](structs.md).
