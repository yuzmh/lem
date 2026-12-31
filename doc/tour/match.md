# Patterns

On this page: `match`, which chooses by the form of a value and takes its parts out at once.

## match

`match` compares a value with patterns, from the top, and runs the first _arm_ that fits.

```rust
fn name(n: u32) -> &str {
    match n {
        0 => "zero",
        1 => "one",
        _ => "many",
    }
}

#[test]
fn names() {
    assert!(name(1) == "one" && name(7) == "many");
}
```

`_` fits everything. A `match` has a value, so it can be the result of a function.

## Every case

The arms have to cover every possible value. That way, a new variant cannot be forgotten: each
`match` that lacks it becomes an error.

```melo
enum Color {
    Red,
    Green,
    Blue,
}

fn code(c: Color) -> u32 {
    match c { // error: this does not cover all values of `Color`
        Red => 1,
        Green => 2,
    }
}

fn main() {}
```

Add the arm `Blue => ..`, or `_` for "all the rest".

## Names in patterns

A name in a pattern takes the part of the value that stands there.

```rust
enum Command {
    Jump(u32),
    Move { x: i32, y: i32 },
}

fn size(c: Command) -> i32 {
    match c {
        Jump(height) => height as i32,
        Move { x, y } => x + y,
    }
}

#[test]
fn sizes() {
    assert!(size(Command::Jump(3)) == 3);
}
```

`height` is the number inside `Jump`. In `Move { x, y }`, the fields become variables of the same
names; `Move { x: a, y: _ }` would call them otherwise, and leave one out.

## Alternatives and ranges

`a | b` fits either, and `1..5` or `1..=5` fits a range of numbers.

```rust
fn kind(n: i32) -> u32 {
    match n {
        1 | 2 | 3 => 1,
        4..10 => 2,
        10.. => 3,
        _ => 0,
    }
}

#[test]
fn kinds() {
    assert!(kind(2) == 1 && kind(9) == 2 && kind(50) == 3 && kind(-1) == 0);
}
```

`4..10` does not include 10.

## Conditions on arms

An `if` behind a pattern adds a test. Such an arm does not count for covering all values.

```rust
fn sign(n: i32) -> i32 {
    match n {
        0 => 0,
        x if x < 0 => -1,
        _ => 1,
    }
}

#[test]
fn signs() {
    assert!(sign(-9) == -1 && sign(9) == 1);
}
```

## Patterns inside of patterns

Patterns nest, so one arm can look deep into a value.

```rust
fn first(pair: (u32, (u32, u32))) -> u32 {
    match pair {
        (0, (a, _)) => a,
        (x, _) => x,
    }
}

#[test]
fn nested() {
    assert!(first((0, (5, 6))) == 5 && first((3, (5, 6))) == 3);
}
```

## Keeping the whole

`name @ pattern` fits the pattern and also names the value.

```rust
fn teen(age: u32) -> u32 {
    match age {
        n @ 13..20 => n,
        _ => 0,
    }
}

#[test]
fn teens() {
    assert!(teen(15) == 15 && teen(30) == 0);
}
```

A name that is a variant or a constant in scope means that one. Every other name is new.

Next: [More patterns](patterns.md).
