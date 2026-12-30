# Patterns

A pattern describes the form of a value, and gives names to its parts. Patterns stand in `match`,
`let`, `if let`, `while let`, and `for`.

## Match

`match` takes the first arm whose pattern fits:

```rust
fn classify(n: i32) -> i32 {
    match n {
        0 => 100,
        1 | 2 | 3 => 200,
        10..20 => 300,
        x if x < 0 => -x,
        _ => 400,
    }
}

#[test]
fn matching() {
    assert!(classify(0) == 100 && classify(3) == 200 && classify(19) == 300);
    assert!(classify(-7) == 7 && classify(20) == 400);
}
```

The arms have to cover all values, or the compiler says "this does not cover all values". An arm
with a condition does not count for this.

## All patterns

| Pattern                             | What fits                                           |
| ----------------------------------- | --------------------------------------------------- |
| `x`, `mut x`                        | everything, with a name                             |
| `_`                                 | everything, without a name                          |
| `5`, `-1`, `'a'`, `true`            | this value                                          |
| `LIMIT`                             | the value of a constant with this name              |
| `1..5`, `1..=5`                     | a number from 1 to below 5, or up to 5              |
| `a \| b`                            | what fits one of them. There are no names in it.    |
| `(a, b)`                            | a tuple                                             |
| `Point { x, y: 0 }`                 | a struct whose fields fit. `x` is short for `x: x`. |
| `Point { x, .. }`                   | the same, without the other fields                  |
| `Some(x)`, `Rect { w, h }`, `Empty` | a variant; `Shape::Empty` works too                 |

They can be in each other:

```rust
fn first(x: Option<(u32, u32)>) -> u32 {
    match x {
        Some((0, b)) => b,
        Some((a, _)) => a,
        None => 0,
    }
}

#[test]
fn nested() {
    assert!(first(Some((0, 5))) == 5 && first(Some((3, 5))) == 3 && first(None) == 0);
}
```

A name that is a variant or a constant means this one. Any other name is new.

## Behind a reference

A pattern for a value also fits a reference to it. The names are references then, so nothing is
moved:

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
fn behind() {
    let mut s = Shape::Circle(1);

    grow(&mut s);

    match &s {
        Circle(r) => assert!(*r == 2),
        Empty => panic!(),
    }
}
```

## One pattern

`if let` runs a block if one pattern fits, and `while let` as long as it does:

```rust
fn half(n: u32) -> Option<u32> {
    if n % 2 == 0 && n > 0 {
        Some(n / 2)
    } else {
        None
    }
}

#[test]
fn halves() {
    let mut n = 40;

    while let Some(x) = half(n) {
        n = x;
    }

    assert!(n == 5);

    let last = if let Some(x) = half(n) { x } else { 0 };

    assert!(last == 0);
}
```

`let` as a condition belongs directly into `if` or `while`, and cannot be joined with `&&`.

## Taking apart

A pattern in `let` has to fit all values. This is how a value gives its fields away:

```rust
struct Pair {
    left: Option<u32>,
    right: Option<u32>,
}

fn swap(p: Pair) -> Pair {
    let Pair { left, right } = p;

    Pair {
        left: right,
        right: left,
    }
}

#[test]
fn apart() {
    let Pair { left, .. } = swap(Pair {
        left: None,
        right: Some(3),
    });

    match left {
        Some(n) => assert!(n == 3),
        None => panic!(),
    }
}
```

What `..` leaves out ends with the value. A type with `impl Drop` cannot be taken apart. An arm with
a condition cannot move its value, as the condition may fail; borrow it, or test it in the arm.
