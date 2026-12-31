# Enums

On this page: a type whose value is one of several cases.

## Variants

An `enum` lists all the forms that a value can have. They are called _variants_.

```rust
enum Direction {
    North,
    South,
}

#[test]
fn directions() {
    let d = Direction::North;

    match d {
        North => assert!(true),
        South => panic!(),
    }
}
```

A variant is written `Direction::North`, or just `North` where the type is already known. `match` is
on the [next page](match.md).

## Variants with values

A variant can carry values, and different variants can carry different ones. One `Shape` is either a
circle with a radius or a rectangle with two sides, never both.

```rust
enum Shape {
    Circle(f64),
    Rect { w: f64, h: f64 },
    Empty,
}

fn area(s: &Shape) -> f64 {
    match s {
        Circle(r) => 3.14 * *r * *r,
        Rect { w, h } => *w * *h,
        Empty => 0.0,
    }
}

#[test]
fn areas() {
    let r = Shape::Rect { w: 2.0, h: 3.0 };

    assert!(area(&r) == 6.0 && area(&Shape::Empty) == 0.0);
}
```

A `match` is the only way to get the values out, so you cannot read the radius of a rectangle.

## Methods on enums

An enum can have `impl` blocks, as a struct does.

```rust
enum Light {
    Red,
    Green,
}

impl Light {
    fn next(&self) -> Light {
        match self {
            Red => Green,
            Green => Red,
        }
    }
}

#[test]
fn turns() {
    match Light::Red.next() {
        Green => assert!(true),
        Red => panic!(),
    }
}
```

## Numbers of variants

Variants without values have numbers, from 0 on, or as written. `as` gives the number.

```rust
enum Color {
    Red,
    Green = 5,
    Blue,
}

#[test]
fn numbers() {
    assert!(Color::Red as u32 == 0 && Color::Blue as u32 == 6);
}
```

## Comparing

Enums and structs are not compared with `==` unless they say how. A [derive](derives.md) writes it:

```rust
#[derive(Equal)]
enum Color {
    Red,
    Blue,
}

#[test]
fn same() {
    let c = Color::Red;

    assert!(c == Color::Red && c != Color::Blue);
}
```

Without the line `#[derive(Equal)]`, the message is that the type has no operator `==`.

Next: [Patterns](match.md).
