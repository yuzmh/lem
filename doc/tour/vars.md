# Variables

On this page: how to name a value, when a name can change, and where it ends. Comments come first:
text behind `//`, or between `/*` and `*/`, is for people, and the compiler skips it.

## let

`let` gives a value a name. The type follows from the value, so you seldom write it.

```rust
#[test]
fn names() {
    let width = 3;
    let height = 4;
    let area = width * height;

    assert!(area == 12);
}
```

Each `let` makes a _variable_. `area` is computed once, when the line is reached.

A name that was not made with `let mut` cannot change. That keeps surprises out of long functions:

```melo
fn main() {
    let x = 1;

    x = 2; // error: this cannot change, because `x` is not `mut`
}
```

## let mut

Write `mut` for a variable that changes.

```rust
#[test]
fn counting() {
    let mut n = 1;

    n = n + 1;
    n += 10;

    assert!(n == 12);
}
```

`n += 10` is short for `n = n + 10`.

## Types

A `:` behind the name says which type the variable has. Write it when the value alone does not say
what you mean.

```rust
#[test]
fn typed() {
    let small: u8 = 200;
    let ready: bool = true;
    let ratio: f64 = 0.5;

    assert!(small == 200 && ready && ratio == 0.5);
}
```

`u8` holds the numbers 0 to 255, `bool` is `true` or `false`, and `f64` has a decimal point. The
next page has all the numbers.

A value that does not fit is an error before the program runs:

```melo
fn main() {
    let x: u8 = 300; // error: this number is not a `u8`
}
```

## A second let

A second `let` with the same name makes a new variable, which hides the old one. This helps when a
value goes through steps and each old form is of no use any more.

```rust
#[test]
fn hidden() {
    let text = "41";
    let text = text.len();
    let text = text + 40;

    assert!(text == 42);
}
```

The type may change with each `let`, as it does here from a text to a number.

## Set later

A variable may get its value after `let`, but only once if it is not `mut`. All ways through the
code have to set it before it is read.

```rust
#[test]
fn later() {
    let limit = 10;
    let label;

    if limit > 5 {
        label = "big";
    } else {
        label = "small";
    }

    assert!(label == "big");
}
```

Without the `else`, the compiler would say that `label` has no value.

## Several at once

The left side of `=` may be a group. All values on the right are computed first, so this swaps:

```rust
#[test]
fn swap() {
    let mut a = 1;
    let mut b = 2;

    (a, b) = (b, a);

    assert!(a == 2 && b == 1);
}
```

`(a, b)` is a _tuple_; [Texts and tuples](texts.md) says more.

A constant is a value that the compiler computes; see [Constants](consts.md).

Next: [Numbers](numbers.md).
