# Structs and enums

## Structs

A struct has fields with names, or in an order, or none:

```rust
struct Point {
    x: i32,
    y: i32,
}

struct Meters(f64);
struct Nothing;

impl Point {
    fn new(x: i32, y: i32) -> Self {
        Self { x, y }
    }

    fn dot(&self, other: &Point) -> i32 {
        self.x * other.x + self.y * other.y
    }

    fn shift(&mut self, by: i32) {
        self.x += by;
        self.y += by;
    }
}

#[test]
fn structs() {
    let mut p = Point::new(3, 4);
    let far = Meters(2.5);
    let none = Nothing;

    p.shift(1);

    assert!(p.dot(&Point { x: 1, y: 10 }) == 54 && far.0 == 2.5);
}
```

- `impl` has the functions of a type, and `Self` is the type itself.
- A function with `self` is called behind a dot. `&self` reads the value, `&mut self` changes it,
  and `self` takes it away from its owner.
- `Point { x, y }` is short for `Point { x: x, y: y }`. All fields have to be there.
- `Point { x: 1, ..p }` takes all others from `p`. If one of them cannot be copied, this takes `p`
  apart, so nobody can use it any more.
- An `impl` stands in the module of its type.

## Enums

A value of an enum is one of its _variants_, which can have values of their own:

```rust
enum Shape {
    Circle(f64),
    Rect { w: f64, h: f64 },
    Empty,
}

impl Shape {
    fn area(&self) -> f64 {
        match self {
            Circle(r) => 3.14 * *r * *r,
            Rect { w, h } => *w * *h,
            Empty => 0.0,
        }
    }
}

#[test]
fn enums() {
    let s: Shape = Rect { w: 2.0, h: 3.0 };

    assert!(s.area() == 6.0 && Shape::Empty.area() == 0.0);
}
```

A variant needs no `Shape::` in a pattern, and nowhere else where a `Shape` is expected.

Variants without values have numbers, from 0 on or as written. `as` gives the number:

```rust
#[derive(Copy, Equal)]
enum Color {
    Red,
    Green = 5,
    Blue,
}

#[test]
fn numbers() {
    let c = Color::Blue;

    assert!(c as u32 == 6 && c != Color::Red);
}
```

## Option and Result

Two enums are always there, from the cask [`core`](core.md):

```lem
#[try]
enum Option<T> { Some(T), None }

#[try]
enum Result<T, E> { Ok(T), Err(E) }
```

`Option<T>` is a value that may be missing, in place of a null. An `Option<&T>` is no larger than a
`&T`. `Result<T, E>` is one that may have failed. [`?`](fn.md#errors) works with both, and with your
own enums that have `#[try]`.

```rust
fn find(a: &[u32], x: u32) -> Option<usize> {
    for i in 0..a.len() {
        if a[i] == x {
            return Some(i);
        }
    }

    None
}

#[test]
fn options() {
    let a = [4u32, 5, 6];

    match find(&a, 6) {
        Some(i) => assert!(i == 2),
        None => panic!(),
    }

    if let Some(i) = find(&a, 7) {
        panic!();
    }
}
```

## Derives

`#[derive(...)]` writes an `impl` for you:

| Derive    | What a type gets                                               |
| --------- | -------------------------------------------------------------- |
| `Copy`    | values are [copied](own.md#copies) and not moved               |
| `Clone`   | a copy that has to be asked for                                |
| `Equal`   | comparison with `==` and `!=`                                  |
| `Order`   | comparison with `<`, `<=`, `>`, `>=` and `<=>`, field by field |
| `Default` | a value to begin with, made of those of the fields             |
| `Hash`    | a number for tables                                            |
| `Debug`   | a text for people who look for mistakes                        |

`Copy` is known to the compiler. All others are macros in `core`, and the page on
[macros](macro.md#derives) shows how to write more. A derive for a type with parameters, such as
`Pair<A, B>`, works for each `A` and `B` that have the trait.

## Operators

An operator calls the function of a trait, so an `impl` gives it to your type:

| Trait                  | Operator                   | Trait               | Operator                      |
| ---------------------- | -------------------------- | ------------------- | ----------------------------- |
| `Add`                  | `a + b`                    | `Shl`, `Shr`        | `a << b`, `a >> b`            |
| `Sub`                  | `a - b`                    | `Neg`, `Not`        | `-a`, `!a`                    |
| `Mul`                  | `a * b`                    | `Equal`             | `a == b`, `a != b`            |
| `Div`, `Rem`           | `a / b`, `a % b`           | `Order`             | `a <=> b`, `a < b`, and so on |
| `And`, `Or`, `Xor`     | `a & b`, `a \| b`, `a ^ b` | `Index`, `IndexMut` | `a[i]`, and a change of it    |
| `AddAssign`, and so on | `a += b`                   | `Deref`, `DerefMut` | `*a`, and a change of it      |

```rust
#[derive(Copy, Equal, Debug)]
struct Vec2 {
    x: i32,
    y: i32,
}

impl Add for Vec2 {
    fn add(self, other: Vec2) -> Vec2 {
        Vec2 {
            x: self.x + other.x,
            y: self.y + other.y,
        }
    }
}

impl Mul for Vec2 {
    fn mul(self, by: i32) -> Vec2 {
        Vec2 {
            x: self.x * by,
            y: self.y * by,
        }
    }
}

impl Order for Vec2 {
    fn order(&self, other: &Vec2) -> Ordering {
        (self.x <=> other.x).then(self.y <=> other.y)
    }
}

#[test]
fn operators() {
    let mut a = Vec2 { x: 1, y: 2 } + Vec2 { x: 3, y: 4 } * 2;

    a += Vec2 { x: 1, y: 0 };

    same!(a, Vec2 { x: 8, y: 10 });
    assert!(a > Vec2 { x: 8, y: 9 });
}
```

The other side and the result can have any type, as in `Mul`, and so can an index. Without an
`AddAssign`, `a += b` is `a = a + b`. What `Deref` returns is also there for fields, functions and
loops, so a type can stand for what is in it, as [`Box`](alloc.md#one-value) does.

## Layout

The fields of a struct lie in the order with the least padding, whatever the order in the source.
The number of a variant lies in a field that has room for it, such as a `bool` or a reference, so
many enums need no space for it.

```rust
struct Mixed {
    a: u8,
    b: u32,
    c: u8,
}

#[repr(c)]
struct AsInC {
    a: u8,
    b: u32,
    c: u8,
}

#[packed]
struct Tight {
    a: u8,
    b: u32,
    c: u8,
}

#[align(64)]
struct Line {
    a: u8,
}

#[test]
fn layout() {
    assert!(size_of::<Mixed>() == 8);
    assert!(size_of::<AsInC>() == 12);
    assert!(size_of::<Tight>() == 6);
    assert!(align_of::<Line>() == 64);
}
```

| Attribute  | Meaning                                                                   |
| ---------- | ------------------------------------------------------------------------- |
| `repr(c)`  | the order and the padding that C has. Use it for all structs that C sees. |
| `packed`   | no padding                                                                |
| `align(n)` | begins at a multiple of `n`, a power of two up to 4096                    |
