# Refinements

On this page: a number type with a rule, which the compiler proves or checks.

## A type with a condition

`type T = U where ...` is a number or a `bool` that always fulfills a condition on `self`.

```rust
type Percent = u8 where self <= 100;

fn part(all: u32, p: Percent) -> u32 {
    all / 100 * p as u32
}

#[test]
fn quarter() {
    assert!(part(500, 25) == 125);
}
```

A `Percent` can be used wherever the rule is needed, and `part` knows that `p` is at most 100.

## Proven or an error

A value becomes a `Percent` where one is expected: in a `let`, a call, a field or a result. A value
that the compiler sees is wrong is an error.

```melo
type Percent = u8 where self <= 100;

fn main() {
    let p: Percent = 101; // error: this value does not fit its type
}
```

## Or checked

A value that the compiler cannot judge is checked when the program runs, and a wrong one ends it.

```rust
type Percent = u8 where self <= 100;

#[inline(never)]
fn read() -> u8 {
    101
}

#[test(panic)]
fn unknown() {
    let p: Percent = read();
}
```

So a refinement is never just believed. `melo check -c` shows where checks stay.

## Arithmetic

In arithmetic, a refinement is a normal number again: `p + 10` is a `u8`. Give the result the type
again if you need the rule.

## A type with a parameter

A refinement can take a number in `<>`. `Below<N>` is an index that always fits into `N` places:

```rust
type Below<N: usize> = usize where self < N;

fn pick(a: &[u8; 16], i: Below<16>) -> u8 {
    a[i]
}

#[test]
fn picked() {
    assert!(pick(&[7; 16], 3) == 7);
}
```

`a[i]` needs no check: the caller has to prove that `i` is below 16.

## Those of core

`core::kind` has the ones that many programs need:

| Name                                              | What it is                              |
| ------------------------------------------------- | --------------------------------------- |
| `Below<N>`                                        | an index into `N` places                |
| `Some8`, `Some16`, `Some32`, `Some64`, `SomeSize` | a number that is not 0                  |
| `Index32`                                         | a `u32` below the largest one           |
| `Ascii`, `Char`                                   | a byte of ASCII, a character of Unicode |
| `Percent`                                         | at most 100                             |
| `Pow2`                                            | a power of two                          |

A number that a type never has can stand for `None`, so this needs no more memory:

```rust
use core::kind::Some32;

#[test]
fn small() {
    same!(__size::<Option<Some32>>(), 4);
}
```

Next: [Contracts](contracts.md).
