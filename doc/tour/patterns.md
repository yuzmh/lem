# More patterns

On this page: patterns for arrays, `if let`, and patterns in `let` and parameters.

## Behind a reference

A pattern also fits a reference to a value. The names are then references, so nothing is moved, and
with `&mut` the parts can change.

```rust
enum Shape {
    Circle(u32),
    Empty,
}

fn grow(s: &mut Shape) {
    match s {
        Circle(r) => *r += 1,
        Empty => {},
    }
}

#[test]
fn growing() {
    let mut s = Shape::Circle(1);

    grow(&mut s);

    match &s {
        Circle(r) => assert!(*r == 2),
        Empty => panic!(),
    }
}
```

`r` has the type `&mut u32`, and `*r` is the number.

## Arrays and slices

A pattern in `[]` fits arrays and slices. One `..` stands for all the other elements, or none.

```rust
fn ends(all: &[u32]) -> u32 {
    match all {
        [] => 0,
        [one] => *one,
        [first, .., last] => *first + *last,
    }
}

#[test]
fn ending() {
    assert!(ends(&[]) == 0 && ends(&[3]) == 3 && ends(&[1, 2, 9]) == 10);
}
```

`name @ ..` gives the rest a name, which makes recursion short:

```rust
fn sum(all: &[u32]) -> u32 {
    match all {
        [] => 0,
        [x, rest @ ..] => *x + sum(rest),
    }
}

#[test]
fn summed() {
    assert!(sum(&[1, 2, 3]) == 6);
}
```

## if let

When only one pattern matters, `if let` is shorter than `match`.

```rust
enum Token {
    Number(u32),
    Plus,
}

#[test]
fn one_case() {
    let t = Token::Number(4);
    let mut n = 0;

    if let Number(x) = t {
        n = x;
    }

    assert!(n == 4);
}
```

It can have an `else`, and `while let` repeats as long as the pattern fits.

## Chains

`&&` joins a pattern with further conditions, which see its names.

```rust
enum Token {
    Number(u32),
    Plus,
}

fn big(t: Token) -> bool {
    if let Number(x) = t && x > 100 { true } else { false }
}

#[test]
fn bigs() {
    assert!(big(Token::Number(200)) && !big(Token::Plus));
}
```

There is no `||` beside them, since the names would be missing on one side.

## let else

`let ... else` is the other way round: the names stay when the pattern fits, and the `else` block
leaves when it does not.

```rust
enum Token {
    Number(u32),
    Plus,
}

fn value(t: Token) -> u32 {
    let Number(x) = t else {
        return 0;
    };

    x + 1
}

#[test]
fn values() {
    assert!(value(Token::Number(4)) == 5 && value(Token::Plus) == 0);
}
```

The block has to end with `return`, `break`, `continue` or `panic!`. Without `else`, a pattern in
`let` has to fit all values:

```text
enum E {
    A(u32),
    B,
}

fn main() {
    let E::A(x) = E::B; // error: this pattern does not cover all values; use `else` or `if let`
}
```

## In let and parameters

A pattern that always fits can stand in `let` or as a parameter.

```rust
struct Point {
    x: i32,
    y: i32,
}

fn area((w, h): (u32, u32)) -> u32 {
    w * h
}

#[test]
fn apart() {
    let Point { x, y: height } = Point { x: 1, y: 2 };

    assert!(x == 1 && height == 2 && area((3, 4)) == 12);
}
```

`..` leaves out the other fields: `let Point { x, .. } = p;`.

The full list of patterns is in the [reference](../ref/patterns.md).

Next: [Missing values and errors](errors.md).
