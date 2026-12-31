# Trait objects

On this page: values of different types behind one reference, chosen when the program runs.

## &dyn Trait

A generic function is made once per type. Sometimes you need one list that holds several types.
`&dyn Area` is a reference to _some_ type with the trait `Area`.

```rust
trait Area {
    fn area(&self) -> u32;
}

struct Square(u32);
struct Rect(u32, u32);

impl Area for Square {
    fn area(&self) -> u32 {
        self.0 * self.0
    }
}

impl Area for Rect {
    fn area(&self) -> u32 {
        self.0 * self.1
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
fn shapes() {
    let (a, b) = (Square(2), Rect(3, 4));
    let all: [&dyn Area; 2] = [&a, &b];

    assert!(total(&all) == 16);
}
```

It is two pointers: one to the value, one to a table of its functions. So a call goes through
memory, and the compiler cannot put it into the caller. `&mut dyn Area` can change the value.

## Owning an object

`Box<dyn Area>` owns the value, on the heap, so it can be returned and stored. A `Box<T>` turns into
one where one is wanted.

```rust
use alloc::{Box, Vec};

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
fn owned() {
    let mut all = Vec::<Box<dyn Area>>::new();

    all.push(Box::new(Square(3)));

    assert!(all[0].area() == 9);
}
```

## What cannot be called

A function of the trait that has parameters in `<>`, has no `self`, or returns `impl Trait` cannot
be called on an object:

```melo
trait Area {
    fn dup<T>(&self, x: T) {}
}

struct S;

impl Area for S {}

fn main() {
    let a: &dyn Area = &S;

    a.dup(1); // error: an object cannot call `dup`
}
```

## A result without a name

`-> impl Area` returns one type with the trait, without saying which. Unlike `dyn`, it is known to
the compiler, so calls stay direct.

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

`impl` is only for results. A parameter takes a type in `<>` instead.

| You want                             | Write                  |
| ------------------------------------ | ---------------------- |
| the type of each caller              | `fn f<T: Area>(x: &T)` |
| several types in one list, not owned | `&dyn Area`            |
| several types in one list, owned     | `Box<dyn Area>`        |
| a result whose type you hide         | `-> impl Area`         |

Next: [Modules](modules.md).
