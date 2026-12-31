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
  them behind `::`, as in `larger::<u8>`. `_` leaves one open, and so does
  leaving out the last ones.

Where neither tells them, any later use in the same function does:

```rust
use alloc::vec::Vec;

#[test]
fn later() {
    let mut all = Vec::new();
    let mut last = None;

    all.push(3u32); // so it is a Vec<u32>
    last = Some(true);

    assert!(all.len() == 1 && last == Some(true));
}
```

The use can also stand before others that need the type:

```rust
fn largest(all: &[u32]) -> Option<u32> {
    let mut best = None;

    for x in all {
        match best {
            Some(b) if b >= *x => {}
            _ => best = Some(*x),
        }
    }

    best
}

#[test]
fn before() {
    assert!(largest(&[1, 5, 3]) == Some(5));
}
```

Two uses that want different types are an error at the second one.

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

`Below<W>` is a [refinement](cond.md#refinements), so `at` needs no check: the caller has proven
that the index fits.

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
- `F: fn(T) -> U` is a bound for [functions and closures](fn.md#functions-that-take-functions), and
  `G: Iter<T>` for [what `for` can go through](fn.md#values-for-loops).
- Native types can have traits, too. An `impl` stands in the cask of the type or of the trait.

Long bounds can stand behind `where`, also for types that are made of others:

```rust
trait Name {
    fn name(&self) -> u32;
}

struct Boxed<T> {
    x: T,
}

impl Name for u32 {
    fn name(&self) -> u32 {
        *self
    }
}

impl Name for Boxed<T>
where
    T: Name,
{
    fn name(&self) -> u32 {
        self.x.name() + 1
    }
}

fn both<A, B>(a: &A, b: &B) -> u32
where
    A: Name,
    Boxed<B>: Name,
{
    a.name()
}

#[test]
fn conditions() {
    assert!(both(&Boxed { x: 1u32 }, &2u32) == 2);
}
```

### Traits that need others

`trait Loud: Name` is only for types that have `Name`, so its functions can use it. A bound
`T: Loud` gives both:

```rust
trait Name {
    fn name(&self) -> u32;
}

trait Loud: Name {
    fn loud(&self) -> u32 {
        self.name() * 10
    }
}

impl Name for u32 {
    fn name(&self) -> u32 {
        *self
    }
}

impl Loud for u32 {}

fn shout<T: Loud>(x: &T) -> u32 {
    x.loud() + x.name()
}

#[test]
fn needs() {
    assert!(shout(&2u32) == 22);
}
```

### Constants and types

A trait can also ask for constants and types. An `impl` gives them, and `T::NAME` or `Self::NAME`
reads them. A constant with a value is there for all types:

```rust
trait Steps {
    const MOST: u32 = 100;

    type Item;

    fn step(&mut self) -> Option<Self::Item>;
}

struct Down(u32);

impl Steps for Down {
    type Item = u32;

    fn step(&mut self) -> Option<u32> {
        if self.0 == 0 {
            return None;
        }

        self.0 -= 1;
        Some(self.0)
    }
}

fn sum<S: Steps<Item = u32>>(mut s: S) -> u32 {
    let mut all = 0;

    while let Some(x) = s.step() && all < S::MOST {
        all += x;
    }

    all
}

#[test]
fn items() {
    assert!(sum(Down(4)) == 6);
}
```

`type Item: Copy;` asks for more, and the bound `Steps<Item = u32>` only takes types with this
`Item`. An `impl` without a trait can have constants, too.

### Traits with parameters

A type can have such a trait once for each argument. What the program does with the result, or the
arguments, tell which one it means:

```rust
trait To<T> {
    fn to(&self) -> T;
}

impl To<u8> for bool {
    fn to(&self) -> u8 {
        if *self { 1 } else { 0 }
    }
}

impl To<&str> for bool {
    fn to(&self) -> &str {
        if *self { "yes" } else { "no" }
    }
}

#[test]
fn parameters() {
    let n: u8 = true.to();
    let s: &str = false.to();

    assert!(n == 1 && s == "no");
}
```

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

A function of the trait with other parameters in `<>`, without `self`, or with `impl` as its result
cannot be called on an object.

### Objects with an owner

`Box<dyn Area>` owns the value, so it can leave the function and be stored. A `Box<T>` becomes one
where it is wanted:

```rust
use alloc::box::Box;
use alloc::vec::Vec;

trait Area {
    fn area(&self) -> u32;
}

struct Square(u32);
struct Dot;

impl Area for Square {
    fn area(&self) -> u32 {
        self.0 * self.0
    }
}

impl Area for Dot {
    fn area(&self) -> u32 {
        0
    }
}

fn shapes() -> Vec<Box<dyn Area>> {
    let mut all = Vec::<Box<dyn Area>>::new();

    all.push(Box::new(Square(3)));
    all.push(Box::new(Dot));
    all
}

#[test]
fn owned() {
    let all = shapes();

    assert!(all[0].area() + all[1].area() == 9);
}
```

The table also has the size of the value and what ends it. A type of your own can do this with
`#[dyn]` on a struct that has its value behind a pointer.

## Results without a name

`-> impl Area` returns one type that has the trait, without saying which. The caller can do with it
what the trait has, and the call stays as fast as with the type itself:

```rust
trait Area {
    fn area(&self) -> u32;
}

struct Square(u32);

impl Area for Square {
    fn area(&self) -> u32 {
        self.0 * self.0
    }
}

fn shape(n: u32) -> impl Area {
    Square(n)
}

#[test]
fn hidden() {
    assert!(shape(3).area() == 9);
}
```

It also is how a function returns [a closure](fn.md#closures-that-leave).

## When errors show

A generic function is checked twice:

1. Once where it is defined: names, the number of arguments, and all types that are known there.
2. Again for each set of types that it is used with. Here, `a > b` is an error if `T` has no `>`.

An error of the second kind stands in the function, and a note names the call that led to it.
Conditions are proven for each set of types, too.
