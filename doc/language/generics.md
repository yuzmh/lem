# Generics and traits

## Types in `<>`

A function, a struct, an enum or a `type` can leave types open. Each use fills them in:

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

fn larger<T: Copy>(a: T, b: T) -> T {
    if a > b {
        a
    } else {
        b
    }
}

#[test]
fn types() {
    let p = Pair { a: 1u8, b: true }.flip();

    assert!(p.a && p.b == 1);
    assert!(larger(3, 9) == 9 && larger(2.5, 1.5) == 2.5);
    assert!(larger::<u8>(1, 2) == 2);
}
```

- An `impl` has the parameters of its type, and does not declare them again.
- The types follow from the arguments or from the wanted result. Where nothing tells them, write
  them behind `::`, as in `larger::<u8>`. `_` leaves one open.
- The compiler makes one function for each set of types, so a generic one is as fast as others.

## Numbers in `<>`

A parameter with a native type stands for a constant:

```rust
type Below<N: usize> = usize where self < N;

struct Grid<T, W: usize, H: usize> {
    cells: [[T; W]; H],
}

impl Grid<T, W, H> {
    const fn size() -> usize {
        W * H
    }

    #[no_panic]
    fn at(&self, x: Below<W>, y: Below<H>) -> &T {
        &self.cells[y][x]
    }
}

#[test]
fn numbers() {
    let g = Grid::<u8, 3, 2> {
        cells: [[1, 2, 3], [4, 5, 6]],
    };

    assert!(*g.at(2, 1) == 6 && Grid::<u8, 3, 2>::size() == 6);
}
```

`Below<W>` is a [refinement](conditions.md#refinements), so `at` needs no check: the caller has
proven that the index fits.

## Traits

A trait names functions that several types have. One with a body is there for all of them, unless an
`impl` has its own:

```rust
trait Area {
    fn area(&self) -> u32;
    fn twice(&self) -> u32 {
        self.area() * 2
    }
}

struct Square {
    side: u32,
}

impl Area for Square {
    fn area(&self) -> u32 {
        self.side * self.side
    }
}

impl Area for u32 {
    fn area(&self) -> u32 {
        *self
    }
}

fn both<A: Area, B: Area>(a: &A, b: &B) -> u32 {
    a.area() + b.twice()
}

#[test]
fn traits() {
    assert!(both(&Square { side: 3 }, &5u32) == 19);
}
```

- `A: Area` is a _bound_: `A` can only be a type with this trait. Join several with `+`, as in
  `T: Area + Copy`.
- `Copy` is a bound as well, for types that are copied.
- `F: fn(T) -> U` is a bound for [functions and
  closures](functions.md#functions-that-take-functions), and `G: gen<T>` for [what `for` can go
  through](functions.md#values-for-loops).
- Native types can have traits, too. An `impl` stands in the cask of the type or of the trait.
- A trait has functions only, and no parameters of its own.

## Trait objects

`&dyn Area` is a reference to any type with the trait. Which one it is, is only known at run time:

```rust
trait Area {
    fn area(&self) -> u32;
}

struct Square {
    side: u32,
}

struct Rect {
    w: u32,
    h: u32,
}

impl Area for Square {
    fn area(&self) -> u32 {
        self.side * self.side
    }
}

impl Area for Rect {
    fn area(&self) -> u32 {
        self.w * self.h
    }
}

fn total(all: &[&dyn Area]) -> u32 {
    let mut sum = 0;

    for x in all {
        sum += x.area();
    }

    sum
}

#[test]
fn objects() {
    let (a, b) = (Square { side: 2 }, Rect { w: 3, h: 4 });
    let all: [&dyn Area; 2] = [&a, &b];

    assert!(total(&all) == 16);
}
```

It is two pointers: one to the value, and one to a table with the functions of its type. So each
call goes through memory, and nothing is known about the function behind it. Use a type in `<>`
where the types are known, and an object where they are mixed. `&mut dyn Area` can change the value.

A function of the trait with other parameters in `<>`, or without `self`, cannot be called on an
object.

## When errors show

A generic function is checked twice:

1. Once where it is defined: names, the number of arguments, and all types that are known there.
2. Again for each set of types that it is used with. Here, `a > b` is an error if `T` has no `>`.

An error of the second kind stands in the function, and a note names the call that led to it.
Conditions are proven for each set of types, too.
