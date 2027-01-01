# Missing values and errors

On this page: `Option` for a value that may be missing, `Result` for a step that may fail, and `?`.

## Option

There is no null. A value that may be missing has the type `Option<T>`, which is either `Some(x)` or
`None`. You have to handle both before you can use it.

```rust
fn find(all: &[u32], x: u32) -> Option<usize> {
    for i in 0..all.len() {
        if all[i] == x {
            return Some(i);
        }
    }

    None
}

#[test]
fn finding() {
    match find(&[4, 5, 6], 6) {
        Some(i) => assert!(i == 2),
        None => panic!(),
    }
}
```

`Option` is an enum of the cask `core`, so it needs no `use`. An `Option<&T>` is no larger than a
`&T`.

## Getting the value

For short code, `Option` has methods.

```rust
#[test]
fn methods() {
    let some: Option<u32> = Some(3);
    let none: Option<u32> = None;

    assert!(some.get() == 3 && none.or(7) == 7);
    assert!(some.is_some() && none.is_none());
}
```

`get` ends the program if there is no value, so use it only where `None` cannot happen.
`expect("why")` does the same, and says why. [`Option`](../cask/core.md#option) has all of them.

## Result

A step that can fail returns `Result<T, E>`: `Ok(x)` with the value, or `Err(e)` with the reason.

```rust
enum Wrong {
    Empty,
    NotDigit,
}

fn digit(text: &str) -> Result<u32, Wrong> {
    if text.len() == 0 {
        return Err(Empty);
    }

    let c = text.bytes()[0];

    if c < '0' || c > '9' {
        return Err(NotDigit);
    }

    Ok((c - '0') as u32)
}

#[test]
fn digits() {
    match digit("7") {
        Ok(n) => assert!(n == 7),
        Err(_) => panic!(),
    }
}
```

An error is just a value, here an enum that lists the reasons.

## The ? operator

Writing a `match` after every step that can fail is long. `x?` gives the value of `Ok`, or returns
the `Err` from the function at once.

```rust
enum Wrong {
    Small,
}

fn check(n: u32) -> Result<u32, Wrong> {
    if n < 10 {
        return Err(Small);
    }

    Ok(n)
}

fn sum(a: u32, b: u32) -> Result<u32, Wrong> {
    Ok(check(a)? + check(b)?)
}

#[test]
fn chained() {
    match sum(10, 3) {
        Err(Small) => assert!(true),
        Ok(_) => panic!(),
    }
}
```

`?` works with `Option` too. The function has to return the same kind of type:

```melo
fn f(x: Option<u32>) -> u32 {
    x? + 1 // error: `?` leaves with a `core::option::Option<u32>`, but the function returns `u32`
}

fn main() {}
```

## Changing the error type

When a function returns another error type than the step it calls, `?` converts with the trait
`From`.

```rust
struct Small(u32);

enum Wrong {
    Size(u32),
}

impl From<Small> for Wrong {
    fn from(x: Small) -> Self {
        Wrong::Size(x.0)
    }
}

fn check(n: u32) -> Result<u32, Small> {
    if n < 10 { Err(Small(n)) } else { Ok(n) }
}

fn run(n: u32) -> Result<u32, Wrong> {
    Ok(check(n)?)
}

#[test]
fn converted() {
    assert!(matches!(run(5), Err(Wrong::Size(5))));
}
```

`matches!(x, pattern)` is `true` when the pattern fits. [Traits](traits.md) explains `impl ... for`.

## main can fail

`main` may return `Result<(), E>`. The program then ends with status 1 if it returns `Err`.

```rust
fn main() -> Result<(), u32> {
    Ok(())
}
```

## Mistakes of the program

`Result` is for what can happen in a right program: a file that is missing, a text that is wrong.
A mistake of the program itself is a _panic_: `panic!`, a failed [`assert!`](contracts.md) or a
failed check ends the program, and nothing catches it.

## Your own

`?` works with any enum that has `#[try]` and two variants: the first one is the good one, and the
second one leaves.

```rust
#[try]
enum Found {
    At(usize),
    Nothing,
}

fn first(all: &[u8]) -> Found {
    if all.len() > 0 { At(0) } else { Nothing }
}

fn next(all: &[u8]) -> Found {
    At(first(all)? + 1)
}

#[test]
fn own() {
    match next(&[5]) {
        At(i) => assert!(i == 1),
        Nothing => panic!(),
    }
}
```

Next: [Owners](moves.md).
