# Structs

On this page: your own types that group fields, and functions that belong to them.

## A struct

A `struct` is a group of values with names. It says what belongs together, where a tuple only says
their order.

```rust
struct Point {
    x: i32,
    y: i32,
}

#[test]
fn points() {
    let p = Point { x: 3, y: 4 };

    assert!(p.x + p.y == 7);
}
```

`Point { x: 3, y: 4 }` makes a value, and `p.x` reads a field. Every field has to be given:

```text
struct Point {
    x: i32,
    y: i32,
}

fn main() {
    let p = Point { x: 3 }; // error: there are 2 values, and not 1
}
```

## Changing a field

Fields change if the whole variable is `mut`. There is no `mut` for one field alone.

```rust
struct Point {
    x: i32,
    y: i32,
}

#[test]
fn moving() {
    let mut p = Point { x: 3, y: 4 };

    p.x += 1;

    assert!(p.x == 4 && p.y == 4);
}
```

## Short forms

A variable with the name of a field can be written alone, and `..old` takes all the other fields
from another value.

```rust
struct Point {
    x: i32,
    y: i32,
}

#[test]
fn short() {
    let x = 1;
    let y = 2;
    let a = Point { x, y };
    let b = Point { y: 9, ..a };

    assert!(b.x == 1 && b.y == 9);
}
```

## Without names

A struct can have fields with numbers, or none at all. The first is a cheap way to make a new type
out of an old one, so that two meanings are not mixed up.

```rust
struct Meters(f64);
struct Marker;

#[test]
fn others() {
    let far = Meters(2.5);
    let here = Marker;

    assert!(far.0 == 2.5);
}
```

A function that takes `Meters` cannot be given a plain `f64`.

## Functions of a type

An `impl` block holds the functions of a type. A function without `self` is called with `::`, and
usually makes a value.

```rust
struct Square {
    side: u32,
}

impl Square {
    fn new(side: u32) -> Self {
        Self { side }
    }
}

#[test]
fn made() {
    let s = Square::new(3);

    assert!(s.side == 3);
}
```

`Self` is the type of the `impl`, here `Square`.

## Methods

A first parameter `self` makes a function that is called behind a dot. How it is written says what
the method does with the value.

```rust
struct Counter {
    n: u32,
}

impl Counter {
    fn get(&self) -> u32 {
        self.n
    }

    fn add(&mut self) {
        self.n += 1;
    }

    fn into_number(self) -> u32 {
        self.n
    }
}

#[test]
fn methods() {
    let mut c = Counter { n: 0 };

    c.add();

    assert!(c.get() == 1 && c.into_number() == 1);
}
```

`&self` reads, `&mut self` changes, and `self` takes the value away from its owner. A method with
`&mut self` needs a `mut` variable. The first pages of [ownership](moves.md) explain what "takes
away" means.

An `impl` stands in the same module as its type, and a type may have several.

Next: [Enums](enums.md).
