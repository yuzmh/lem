# Owners

On this page: who owns a value, what a _move_ is, and which values are copied instead.

## One owner

Each value has one _owner_: a variable, a field, or an element of an array. The value ends when its
owner does. This happens at a place known when you compile, so Melo needs no collector and no
`free`.

To see why this matters, take a text that lives on the heap, a `Str`. Its memory has to be given
back exactly once.

```rust
use alloc::Str;

fn main() {
    let name = Str::from("Ada");

    println!("{name}");
}
```

`name` owns the text. At the end of `main`, the variable ends, and the memory is given back.
`use alloc::Str;` brings the type from the cask [`alloc`](../cask/index.md).

## Moves

Passing the value to a function, or giving it to another variable, _moves_ it. The old name has
nothing after that. So two names never give the same memory back.

```melo
use alloc::Str;

fn eat(s: Str) {}

fn main() {
    let name = Str::from("Ada");

    eat(name);
    eat(name); // error: `name` has no value here
}
```

The message says that `name` was already moved by the first call.

## Ways through the code

The compiler follows every way. If a value was moved on only one of them, using it afterwards is an
error too.

```melo
use alloc::Str;

fn eat(s: Str) {}

fn main() {
    let name = Str::from("Ada");

    if name.len() > 2 {
        eat(name);
    }

    eat(name); // error: `name` may have been moved before
}
```

## Taking a value back

A function can give a value back, and a `mut` variable can get a new one.

```rust
use alloc::Str;

fn greet(mut s: Str) -> Str {
    s += "!";
    s
}

#[test]
fn give_back() {
    let mut name = Str::from("Ada");

    name = greet(name);

    assert!(name.len() == 4);
}
```

Moving values back and forth is rarely what you want. To let a function _look_ at a value, pass a
[reference](borrow.md).

## Copies

Small values are copied instead of moved: numbers, `bool`, references `&T`, pointers, functions, and
arrays and tuples of these. Both names stay usable.

```rust
fn double(n: u32) -> u32 {
    n * 2
}

#[test]
fn copies() {
    let n = 4;

    assert!(double(n) == 8 && n == 4);
}
```

## Copying your own types

Your type is moved, unless it says `#[derive(Copy)]`. That works if all its fields can be copied.

```rust
#[derive(Copy)]
struct Point {
    x: i32,
    y: i32,
}

fn left(p: Point) -> i32 {
    p.x
}

#[test]
fn twice() {
    let p = Point { x: 1, y: 2 };

    assert!(left(p) + left(p) == 2);
}
```

Without the line, the second `left(p)` would be an error. A type with a [`Drop`](drop.md) cannot be
copied, and neither can `&mut T`.

## Clone

To get a second value of a type that moves, ask with `clone()`. This is a visible step, because it
may cost memory and time.

```rust
use alloc::Str;

#[test]
fn cloned() {
    let a = Str::from("Ada");
    let mut b = a.clone();

    b += "!";

    assert!(a.len() == 3 && b.len() == 4);
}
```

## Moving out of a struct

A field can be moved out of a variable. The other fields stay, but the whole can't be used until the
field has a new value.

```rust
use alloc::Str;

struct Page {
    title: Str,
    lines: u32,
}

#[test]
fn part() {
    let page = Page {
        title: Str::from("Melo"),
        lines: 3,
    };
    let title = page.title;

    assert!(title.len() == 4 && page.lines == 3);
}
```

Values cannot be moved out of a reference or an element of a list, because the owner would be left
with a hole. The message says `cannot be moved out of what contains it`.

Next: [References](borrow.md).
