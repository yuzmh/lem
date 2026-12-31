# Generics

On this page: one function or type that works for many types.

## A generic function

Write a name for a type in `<>`, and use it for the types of the parameters. Every call fills it in.

```rust
fn first<T: Copy>(all: &[T]) -> T {
    all[0]
}

#[test]
fn firsts() {
    assert!(first(&[1, 2, 3]) == 1);
    assert!(first(&["a", "b"]) == "a");
}
```

`T` stands for any type. `: Copy` is a _bound_: `first` returns a copy, so `T` has to be a type that
is copied. The compiler makes one version of the function for each type, so a generic function is as
fast as one that is written for one type.

## Writing the type

The compiler takes the type from the arguments, or from what the result is used as. When nothing
says it, write it behind `::`.

```rust
fn larger<T: Copy>(a: T, b: T) -> T {
    if a > b { a } else { b }
}

#[test]
fn chosen() {
    assert!(larger::<u8>(1, 2) == 2);
}
```

A later line can also decide the type. This `Vec` is a `Vec<u32>` because of what is pushed:

```rust
use alloc::Vec;

#[test]
fn later() {
    let mut all = Vec::new();

    all.push(3u32);

    assert!(all.len() == 1);
}
```

If nothing decides, the compiler says `nothing tells what T is`.

## Generic types

Structs and enums take types in `<>` too. An `impl` uses the same names and does not declare them
again.

```rust
struct Pair<A, B> {
    a: A,
    b: B,
}

impl Pair<A, B> {
    fn flip(self) -> Pair<B, A> {
        let Pair { a, b } = self;

        Pair { a: b, b: a }
    }
}

#[test]
fn flipped() {
    let p = Pair { a: 1u8, b: true }.flip();

    assert!(p.a && p.b == 1);
}
```

`Option<T>` and `Vec<T>` are such types.

## Impls for one choice

A type or a number in the `<>` of an `impl`, and not a new name, makes it one for only this choice.
It can stand beside one for all types, and one place can be chosen while another keeps its name, as
in `impl Pair<u8, B>`. Such an `impl` can also be for a trait.

```rust
struct List<T, N: usize> {
    all: [T; N],
}

impl List<T, N> {
    fn len(&self) -> usize {
        N
    }
}

impl List<u8, N> {
    fn sum(&self) -> u32 {
        let mut sum = 0;

        for x in &self.all {
            sum += *x as u32;
        }

        sum
    }
}

#[test]
fn sums() {
    let bytes = List { all: [1u8, 2, 3] };

    assert!(bytes.sum() == 6 && bytes.len() == 3);
}
```

A list of `bool` has no function `sum`. Two of these cannot give the same thing to one type:

```melo
impl List<u8, N> {
    fn len(&self) -> usize { // error: the type already has a function `len`
        0
    }
}
```

What stands there is the type if something in the module has this name, and else a new name.

## Numbers in <>

A parameter can also be a number. Write its type, as in `const` in other languages.

```rust
struct Grid<T, W: usize, H: usize> {
    cells: [[T; W]; H],
}

impl Grid<T, W, H> {
    const fn size() -> usize {
        W * H
    }
}

#[test]
fn sizes() {
    assert!(Grid::<u8, 3, 2>::size() == 6);
}
```

`const fn` is a function that can also [run in the compiler](consts.md).

## When errors show

A generic function is checked where it is written, and again for every set of types that it is used
with. An error about a type, such as a missing operator, points into the function, and a note shows
the call that led there.

```melo
struct P;

fn larger<T>(a: T, b: T) -> T {
    if a > b { a } else { b } // error: `P` has no operator `>`
}

fn main() {
    larger(P, P);
}
```

A bound such as `T: Order` moves the error to the call, where it belongs. See
[traits](traits.md).

Next: [Traits](traits.md).
