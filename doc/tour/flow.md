# Control flow

On this page: choosing between ways, repeating, and why `if` and `loop` have values.

## if

`if` runs a block when a condition is true. The condition is a `bool`, without parentheses.

```rust
fn size(n: u32) -> u32 {
    if n > 100 {
        3
    } else if n > 10 {
        2
    } else {
        1
    }
}

#[test]
fn sizes() {
    assert!(size(500) == 3 && size(50) == 2 && size(5) == 1);
}
```

The braces are needed, even around one statement.

## Blocks have values

A block has the value of its last expression, if no `;` follows it. So `if` can give a value
to a variable, and Melo needs no `a ? b : c`.

```rust
#[test]
fn value() {
    let n = 7;
    let kind = if n % 2 == 0 { "even" } else { "odd" };

    assert!(kind == "odd");
}
```

Both ways have to give the same type:

```melo
fn main() {
    let x = if true { 1 } else { "one" }; // error: expected `i32`, but this is `&str`
}
```

An `if` without `else` has no value to give, so it cannot be used as one.

## while

`while` repeats as long as the condition is true.

```rust
#[test]
fn halve() {
    let mut n = 100;
    let mut steps = 0;

    while n > 1 {
        n /= 2;
        steps += 1;
    }

    assert!(steps == 6);
}
```

## for

`for` runs once for each number of a range. `0..5` is 0 to 4, and `0..=5` includes the 5.

```rust
#[test]
fn ranges() {
    let mut sum = 0;

    for i in 0..5 {
        sum += i;
    }

    for i in 0..=2 {
        sum += i;
    }

    assert!(sum == 13);
}
```

`0..` has no end: the loop goes on until something leaves it, or the number gets too large for its
type, which ends the program.

`for` also goes through [arrays](arrays.md), all [containers](../cask/maps.md) and
[generators](iter.md): `for (name, n) in &scores`.

## break and continue

`break` leaves a loop, and `continue` starts its next turn.

```rust
#[test]
fn skip() {
    let mut sum = 0;

    for i in 0..10 {
        if i == 3 {
            continue;
        }
        if i == 6 {
            break;
        }

        sum += i;
    }

    assert!(sum == 12);
}
```

This adds 0, 1, 2, 4 and 5.

## loop

`loop` repeats forever, until a `break`. `break` can carry a value out, which is then the value of
the whole loop.

```rust
#[test]
fn power() {
    let mut k = 1;

    let first = loop {
        k *= 2;

        if k > 50 {
            break k;
        }
    };

    assert!(first == 64);
}
```

Use it when the test belongs in the middle of the body.

## Labels

A `break` is for the nearest loop. A name with `'` before an outer loop lets `break` or `continue`
mean that one.

```rust
#[test]
fn pairs() {
    let mut found = 0;

    'outer: for a in 1..10 {
        for b in a..10 {
            if a * b == 12 {
                found = a * 10 + b;
                break 'outer;
            }
        }
    }

    assert!(found == 26);
}
```

A block can have a label too, and `break 'name value` leaves it with a value.

Next: [Functions](funcs.md).
