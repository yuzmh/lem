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
| `x @ 1..5`                          | what fits the pattern behind `@`, with a name       |
| `5`, `-1`, `'a'`, `true`            | this value                                          |
| `LIMIT`                             | the value of a constant with this name              |
| `1..5`, `1..=5`                     | a number from 1 to below 5, or up to 5              |
| `5..`, `..5`, `..=5`                | a number from 5 on, below 5, or up to 5             |
| `a \| b`                            | what fits one of them; both have the same names     |
| `[a, b]`                            | an array or a slice with two elements               |
| `[a, .., b]`                        | one with at least two: the first and the last       |
| `[a, rest @ ..]`                    | the same, where `rest` is the slice of all others   |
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

## Lists

A pattern in `[]` is for an array, or for a slice behind a reference. One `..` in it stands for all
elements that the others leave, also for none:

```rust
fn sum(all: &[u32]) -> u32 {
    match all {
        [] => 0,
        [x, rest @ ..] => *x + sum(rest),
    }
}

fn swap_ends(all: &mut [u32]) {
    if let [a, .., b] = all {
        let old = *a;

        *a = *b;
        *b = old;
    }
}

#[test]
fn lists() {
    let mut all = [1u32, 2, 3];
    let [first, ..] = all;

    swap_ends(&mut all);
    assert!(sum(&all) == 6 && all[0] == 3 && first == 1);
}
```

The names are for different elements, so all of them can change at once. `let [a, b] = all` moves
elements that cannot be copied out of the array.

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

`&&` joins such conditions with others, in `if`, `while`, and behind the `if` of an arm. Each sees
the names of those before it. There is no `||` beside them, as the names would be missing then.

```rust
fn both(a: Option<u32>, b: Option<u32>) -> u32 {
    if let Some(x) = a && x > 2 && let Some(y) = b { x + y } else { 0 }
}

#[test]
fn joined() {
    assert!(both(Some(3), Some(4)) == 7 && both(Some(1), Some(4)) == 0);
}
```

`let ... else` is for the other way round: the names stay, and what does not fit leaves. The block
behind `else` has to end with `return`, `break`, `continue` or `panic!`.

```rust
fn next(x: Option<u32>) -> u32 {
    let Some(x) = x else {
        return 0;
    };

    x + 1
}

#[test]
fn others() {
    assert!(next(Some(4)) == 5 && next(None) == 0);
}
```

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

A parameter of a function can be such a pattern, too:

```rust
fn area((w, h): (u32, u32)) -> u32 {
    w * h
}

#[test]
fn parameter() {
    assert!(area((2, 3)) == 6);
}
```

What `..` leaves out ends with the value. The name in `[a, rest @ ..]` stands for an array here, as it
takes the elements. A type with `impl Drop` cannot be taken apart. In an arm
with a condition, the condition can only look at the names, and they move once it holds:

```rust
use alloc::vec::Vec;

fn longer(v: Option<Vec<u8>>, n: usize) -> Vec<u8> {
    match v {
        Some(v) if v.len() > n => v,
        _ => Vec::new(),
    }
}

#[test]
fn conditions() {
    assert!(longer(None, 0).len() == 0);
}
```
