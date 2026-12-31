# Contracts

On this page: conditions on functions, structs and places in the code.

## Before a call

`#[pre(c)]` is a duty of the caller: `c` has to be true when the function is called.

```rust
#[pre(b != 0)]
fn div(a: u32, b: u32) -> u32 {
    a / b
}

#[test]
fn divides() {
    assert!(div(144, 3) == 48);
}
```

Inside `div`, `b != 0` is known, so the division needs no check. A call that can never be right is
an error:

```text
#[pre(b != 0)]
fn div(a: u32, b: u32) -> u32 {
    a / b
}

fn main() {
    div(1, 0); // error: this call breaks a condition of the function
}
```

## After a call

`#[post(c)]` is the promise of the function about `result`.

```rust
#[pre(b != 0)]
#[post(result <= a)]
fn div(a: u32, b: u32) -> u32 {
    a / b
}

fn rest(a: u32) -> u32 {
    a - div(a, 4)
}

#[test]
fn rests() {
    assert!(rest(100) == 75);
}
```

In `rest`, the compiler knows that `div(a, 4) <= a`, so the subtraction needs no check. It does not
have to look into `div`.

## What a condition may use

The parameters, their fields and lengths, and functions that are `const` or `pure`. Join parts with
`&&`, or write several attributes.

```rust
#[pre(a.len() == b.len())]
fn dot(a: &[u32], b: &[u32]) -> u64 {
    let mut all = 0;

    for i in 0..a.len() {
        all += a[i] as u64 * b[i] as u64;
    }

    all
}

#[test]
fn dots() {
    assert!(dot(&[1, 2], &[3, 4]) == 11);
}
```

## Invariants

`#[inv(c)]` is what is always true for a struct.

```rust
#[inv(self.low <= self.high)]
struct Span {
    low: u32,
    high: u32,
}

impl Span {
    fn size(&self) -> u32 {
        self.high - self.low
    }
}

#[test]
fn spans() {
    let s = Span { low: 2, high: 5 };

    assert!(s.size() == 3);
}
```

`size` cannot go below zero, so it needs no check. The invariant is checked when a value is made,
and after each assignment to a field in the condition:

```text
#[inv(self.low <= self.high)]
struct Span {
    low: u32,
    high: u32,
}

fn main() {
    let mut s = Span { low: 1, high: 2 };

    s.low = 5; // error: this breaks the invariant of the struct
}
```

To change two fields that must agree, assign the whole struct: `*s = Span { low, high };`. A field
of an invariant cannot be borrowed with `&mut`, since nobody could check it then.

## assert

`assert!(c)` checks `c` at this place. A second argument is a text for the message.

```rust
fn half(n: u32) -> u32 {
    assert!(n % 2 == 0, "an odd number has no half");
    n / 2
}

#[test(panic)]
fn odd() {
    half(core::mem::keep(3));
}
```

`keep(x)` returns `x` and hides its value from the compiler. `assert!` stays in every build.

## Proven, checked or wrong

The same three rules hold for all conditions, and for overflow, division, shifts and indices:

1. What is proven costs nothing.
2. What can never hold is an error, except for `assert!`.
3. All else is checked while the program runs, and ends it on failure.

Next: [Proofs](proofs.md).
