# Values and types

The compiler knows the type of each value. It is one of these, or one that a program makes:

| Kind                    | Types                                                                 |
| ----------------------- | --------------------------------------------------------------------- |
| Booleans                | `bool`, which is `true` or `false`                                    |
| integers without a sign | `u8`, `u16`, `u32`, `u64`, `u128`, `usize`                            |
| integers with a sign    | `i8`, `i16`, `i32`, `i64`, `i128`, `isize`                            |
| floats                  | `f32`, `f64`, and with their [features](feat.md) `f16`, `f80`, `f128` |
| several values          | arrays `[T; N]`, tuples `(T, U)`                                      |
| parts of memory         | slices `[T]` and texts `str`, which are always behind a reference     |
| references              | `&T`, `&mut T`                                                        |
| pointers                | `*const T`, `*mut T`                                                  |
| functions               | `fn(T, U) -> V`                                                       |
| made by LEM             | `range<T>`, `gen<T>`, `atomic<T>`                                     |
| nothing                 | `()`, and `never` for what does not return                            |

Native types have names in lowercase. All others are written like `Point`. `usize` and `isize` are
as wide as an address.

## Variables

`let` makes a variable, and `let mut` one that can change. The type follows from the value, or
stands behind `:`.

```rust
#[test]
fn variables() {
    let a = 5;
    let b: u8 = 200;
    let mut n = a * 2;

    n += b as i32;

    let a = n + 1;
    let late;

    if a > 200 {
        late = 1;
    } else {
        late = 2;
    }

    assert!(a == 211 && late == 1);
}
```

- A second `let a` makes a new variable, and hides the old one up to the end of the block.
- A variable may get its value later, but only once if it is not `mut`. Reading it before is an
  error.
- `(a, b) = (b, a)` sets several places at once. All values are computed first. Arrays and structs
  work the same way, and `_` leaves a value out.

## Numbers

```rust
#[test]
fn numbers() {
    assert!(1_000 == 0x3e8 && 0b101 == 0o5);
    assert!(255u8 as u32 + 1 == 256);
    assert!('a' == 97 && '\n' == 10);
    assert!(2.5e3 == 2500.0 && 1f32 / 2.0 == 0.5);
}
```

- A type can stand right behind a number, as in `255u8` and `1f32`.
- Without one, a number takes the type that its first use asks for. If nothing asks, it is an `i32`
  or an `f64`. It also becomes that as a part of an array or a tuple.
- A character in `'...'` is the number of its code, and has no type of its own.
- A number that does not fit into its type is an error.

## Arithmetic

| Operator          | Meaning                                                                                               |
| ----------------- | ----------------------------------------------------------------------------------------------------- |
| `+ - * /` `%`     | the usual ones. An integer result that does not fit ends the program, and so does a division by zero. |
| `+% -% *%`        | the same for integers, but wrapping around. `a +%= b` assigns, too.                                   |
| `& \| ^ !`        | bits of integers, and logic on `bool`                                                                 |
| `<< >>`           | shifts. `>>` fills with the sign if there is one. Too many bits end the program.                      |
| `== != < <= > >=` | comparisons, with a `bool` as the result                                                              |
| `<=>`             | how both compare: `Less`, `Same` or `Greater`                                                         |
| `&& \|\| !`       | logic; the right side only runs if it matters                                                         |

```rust
#[test]
fn arithmetic() {
    assert!(7 / 2 == 3 && -7 / 2 == -3 && -7 % 3 == -1);
    assert!(255u8 +% 1 == 0 && 200u8 *% 2 == 144);
    assert!((1 << 4) | 3 == 19 && !0u8 == 255);
    assert!(-8i32 >> 1 == -4);
}

fn largest() -> u8 {
    255
}

#[test(panic)]
fn overflow() {
    largest() + 1;
}
```

Both sides have the same type; nothing is converted for you. Your own types get these operators with
[traits](struct.md#operators). Comparisons do not follow one another: write `a < b && b < c`. Unlike
in C, `&`, `^` and `|` bind stronger than comparisons, so `x & 1 == 0` means `(x & 1) == 0`. The
[reference](ref.md#operators) has the order of all of them.

The checks for overflow stay in all [profiles](../tool/prof.md), unless the compiler
[proves](cond.md) that they cannot fail.

## Conversions

Only `as` changes the type of a number:

```rust
#[test]
fn conversions() {
    assert!(300u16 as u8 == 44);
    assert!(-1i32 as u8 == 255 && -1i32 as u64 == 0xffff_ffff_ffff_ffff);
    assert!(3.99 as i32 == 3 && 1e20 as i32 == 2147483647 && -1.0 as u8 == 0);
    assert!(true as u8 == 1);
}
```

| From                 | To               | Result                                                                               |
| -------------------- | ---------------- | ------------------------------------------------------------------------------------ |
| integer              | integer          | the lower bits. Wider ones are filled with the sign, or with zeros if there is none. |
| integer              | float            | the closest one                                                                      |
| float                | integer          | rounded to zero, and the closest number of the type if it does not fit               |
| float                | float            | the closest one                                                                      |
| `bool`               | integer          | 0 or 1                                                                               |
| enum without values  | integer          | the number of the variant                                                            |
| `&T`, `&[T]`, `&str` | pointer          | the address; `*const u8` for a text                                                  |
| pointer              | pointer, `usize` | the same address                                                                     |
| `usize`              | pointer          | the address                                                                          |

## Arrays and slices

An array has a length that is part of its type. A slice is a reference to several elements in a row,
and knows its length when the program runs.

```rust
fn sum(a: &[u32]) -> u32 {
    let mut n = 0;

    for x in a {
        n += *x;
    }

    n
}

#[test]
fn arrays() {
    let mut a = [1u32, 2, 3, 4];
    let zeros = [0u8; 100];
    let grid = [[1, 2, 3], [4, 5, 6]];

    a[0] = 10;

    assert!(sum(&a) == 19 && sum(&a[1..3]) == 5);
    assert!(zeros.len() == 100 && grid[1][2] == 6);
}
```

- An index is a `usize`. One that is out of bounds ends the program, or is an error if the compiler
  knows it.
- `a[from..to]` is the part from `from` to before `to`. Each of them can be left out, as in
  `a[..2]`, `a[1..]` and `a[..]`. `..=` is only for loops and patterns.
- `[x; n]` needs an `x` that can be [copied](own.md#copies).

## Texts

A text has the type `&str`: bytes in UTF-8, with a length and without a zero at the end.

```rust
#[test]
fn texts() {
    let s = "h\u{e9}\n";

    assert!(s.len() == 4);
}
```

The escapes are `\n`, `\t`, `\r`, `\0`, `\\`, `\"`, `\'`, `\x41` for a byte, and `\u{e9}` for a
character. A `\` at the end of a line joins it with the next one, without the spaces that this
begins with. In `r"a\b"`, and in `r#"a "b" c"#`, nothing has a meaning. For a function of C, end the text with `\0` and convert it, as in
`"text\0" as *const u8`. The cask `core` has [functions of texts](core.md#texts-and-numbers), and
`alloc` has a [`String`](alloc.md#texts) that grows.

## Tuples

```rust
fn divide(a: u32, b: u32) -> (u32, u32) {
    (a / b, a % b)
}

#[test]
fn tuples() {
    let (whole, rest) = divide(17, 5);
    let both = divide(9, 2);

    assert!(whole == 3 && rest == 2 && both.0 == 4);
}
```

Write `(t.1).0` for a part of a part, since `1.0` is a number. Tuples are compared, hashed and
printed if all their parts can be.

## Blocks, conditions and loops

A block has the value of its last expression, if there is no `;` behind it. So `if`, `match` and
`loop` have values, too.

```rust
#[test]
fn flow() {
    let n = 7;
    let kind = if n % 2 == 0 { 'e' } else { 'o' };
    let mut sum = 0u32;

    for i in 0..10 {
        if i == 3 {
            continue;
        }
        if i == 7 {
            break;
        }

        sum += i;
    }

    let mut k = 1;
    let power = loop {
        k *= 2;

        if k > 50 {
            break k;
        }
    };

    while k > 1 {
        k /= 2;
    }

    assert!(kind == 'o' && sum == 18 && power == 64 && k == 1);
}
```

- `for i in a..b` leaves `b` out, and `a..=b` has it.
- `for x in &v` goes through an array or a slice and gives references, as `for x in &mut v` does.
- `for x in g` calls `g.next()` until there is nothing left. This works for [generators](gen.md),
  and for each type with a function [`next`](fn.md#values-for-loops).
- `break x` gives a `loop` its value.

A label is a name with `'` before a loop. `break` and `continue` with it are for this loop, and not
for the nearest one. A block can have a label, too, and `break` leaves it with a value:

```rust
fn pair(a: &[u32], sum: u32) -> u32 {
    'all: for x in a {
        for y in a {
            if *x + *y == sum {
                break 'all;
            }

            if *y > sum {
                continue 'all;
            }
        }
    }

    'size: {
        if sum < 10 {
            break 'size 1;
        }

        2
    }
}

#[test]
fn labels() {
    assert!(pair(&[1, 2, 3], 5) == 1 && pair(&[1], 50) == 2);
}
```
