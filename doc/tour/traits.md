# Traits

On this page: a list of functions that several types can have, and how to require it.

## A trait

A `trait` names functions that types can provide. An `impl Trait for Type` provides them.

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

#[test]
fn squares() {
    assert!(Square(3).area() == 9);
}
```

A missing function is an error: `the function area of the trait is missing`.

## Bounds

`<T: Area>` allows only types with the trait, and lets the function use it.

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

fn total<T: Area>(all: &[T]) -> u32 {
    let mut sum = 0;

    for x in all {
        sum += x.area();
    }

    sum
}

#[test]
fn totals() {
    assert!(total(&[Square(1), Square(2)]) == 5);
}
```

Calling it with a type that has no `impl` is an error at the call:

```melo
trait Area {
    fn area(&self) -> u32;
}

struct Circle;

fn total<T: Area>(x: T) {}

fn main() {
    total(Circle); // error: `Circle` has no impl of the trait `Area`
}
```

## Any type with a trait

`impl Area` as the type of a parameter is short for a `T: Area` that needs no name:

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

fn twice(x: &impl Area) -> u32 {
    x.area() * 2
}

#[test]
fn doubled() {
    assert!(twice(&Square(3)) == 18);
}
```

## Several bounds

Join bounds with `+`, as in `T: Area + Copy`. Long bounds go behind `where`.

```rust
trait Name {
    fn name(&self) -> u32;
}

impl Name for u32 {
    fn name(&self) -> u32 {
        *self
    }
}

fn sum<A, B>(a: &A, b: &B) -> u32
where
    A: Name,
    B: Name,
{
    a.name() + b.name()
}

#[test]
fn both() {
    assert!(sum(&1u32, &2u32) == 3);
}
```

Built-in types can have your traits, as `u32` does here. An `impl` has to be in the cask of the type
or of the trait.

## Default functions

A function with a body in the trait is there for every type, unless an `impl` writes its own.

```rust
trait Area {
    fn area(&self) -> u32;

    fn double(&self) -> u32 {
        self.area() * 2
    }
}

struct Unit;

impl Area for Unit {
    fn area(&self) -> u32 {
        1
    }
}

#[test]
fn doubled() {
    assert!(Unit.double() == 2);
}
```

## Traits that need others

`trait Loud: Name` can only be implemented by types that have `Name`, so its functions can use it.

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

#[test]
fn louder() {
    assert!(2u32.loud() == 20);
}
```

A bound `T: Loud` gives the functions of both.

## Types and constants in traits

A trait can ask for a type or a constant, which each `impl` gives. Code writes `T::NAME` or
`Self::NAME` to read them.

```rust
trait Shape {
    const SIDES: u32;

    type Size;

    fn size(&self) -> Self::Size;
}

struct Square(u32);

impl Shape for Square {
    const SIDES: u32 = 4;

    type Size = u32;

    fn size(&self) -> u32 {
        self.0
    }
}

#[test]
fn shapes() {
    assert!(Square::SIDES == 4 && Square(7).size() == 7);
}
```

A constant may have a value in the trait, for all types. `Shape<Size = u32>` as a bound takes only
types whose `Size` is `u32`, and `type Size: Copy;` asks more of the type.

## Traits with parameters

A trait can have a parameter in `<>`, so that a type implements it once for each argument.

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
fn convert() {
    let n: u8 = true.to();
    let s: &str = false.to();

    assert!(n == 1 && s == "no");
}
```

The wanted type decides which `impl` runs.

## Traits of core

Many traits are already there, such as `Copy`, `Clone`, `Debug`, `Equal`, `Order`, `Drop` and
`Iter`. [Operators](operators.md) are traits too.

Next: [Operators](operators.md).
