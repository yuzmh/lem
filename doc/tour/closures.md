# Closures

On this page: functions as values, and functions without a name that use what is around them.

## Functions as values

`fn(u32) -> u32` is the type of a function. A function name is a value of it.

```rust
fn double(n: u32) -> u32 {
    n * 2
}

fn apply(f: fn(u32) -> u32, x: u32) -> u32 {
    f(x)
}

#[test]
fn applied() {
    assert!(apply(double, 4) == 8);
}
```

## A closure

A _closure_ is a function written where it is used: `|x| x + 1`. Its parameters are between `|`,
and it may use the variables around it.

```rust
#[test]
fn closures() {
    let step = 10;
    let add = |x| x + step;

    assert!(add(5) == 15);
}
```

The types of the parameters follow from the body and the calls, or stand behind `:`. A result type
needs a block: `|x: u32| -> u32 { x }`.

## How variables are taken

The body decides how a closure holds a variable. There is nothing like `move` to write.

| The body                          | The closure            |
| --------------------------------- | ---------------------- |
| reads it, and it can be copied    | takes a copy           |
| reads it, and it cannot be copied | borrows it with `&`    |
| changes it                        | borrows it with `&mut` |
| gives it away                     | moves it into itself   |

A variable that is borrowed stays borrowed while the closure is used:

```rust
#[test]
fn counting() {
    let mut n = 0;
    let mut add = |by: u32| n += by;

    add(2);
    add(3);

    assert!(n == 5);
}
```

Reading `n` between the two calls would be an error.

## Taking a closure

Each closure has its own type, which nobody can write. So a parameter is generic, with a bound
`fn(...)`.

```rust
fn count<F: fn(u32) -> bool>(n: u32, good: F) -> u32 {
    let mut found = 0;

    for i in 0..n {
        if good(i) {
            found += 1;
        }
    }

    found
}

#[test]
fn threes() {
    assert!(count(10, |i| i % 3 == 0) == 4);
}
```

The bound tells the type of `i`, and the compiler can put the closure into the loop, so it costs
nothing.

A parameter of the type `fn(T) -> U` instead takes only functions and closures that use nothing
around them:

```melo
fn apply(f: fn(u32) -> u32) -> u32 {
    f(1)
}

fn main() {
    let by = 2;

    apply(|x| x + by); // error: expected `fn(u32) -> u32`, but this is `main{0}`
}
```

`main{0}` is the name of the closure.

## Returning a closure

`impl fn(...)` is the result type of a function that returns one closure. The closure takes along
what it uses.

```rust
fn adder(n: u32) -> impl fn(u32) -> u32 {
    |x| x + n
}

#[test]
fn made() {
    assert!(adder(2)(3) == 5);
}
```

A returned closure can keep a state of its own:

```rust
fn counter() -> impl fn() -> u32 {
    let mut n = 0u32;

    || {
        n += 1;
        n
    }
}

#[test]
fn counts() {
    let mut next = counter();

    next();

    assert!(next() == 2);
}
```

## Different closures

When a function returns one of several closures, or a struct stores one, use
`Box<dyn fn(u32) -> u32>`. It holds any closure of that shape on the heap; see
[objects](objects.md).

```rust
use alloc::Box;

fn pick(up: bool, n: u32) -> Box<dyn fn(u32) -> u32> {
    if up {
        return Box::new(|x| x + n);
    }

    Box::new(|x| x - n)
}

#[test]
fn picked() {
    assert!(pick(true, 1)(5) == 6 && pick(false, 1)(5) == 4);
}
```

Such a closure cannot change what it took. For one that does, write `dyn mut fn`. A call can change
this object, so it needs a `mut` variable, or `&mut`:

```rust
use alloc::Box;

fn counter() -> Box<dyn mut fn() -> u32> {
    let mut n = 0u32;

    Box::new(|| {
        n += 1;
        n
    })
}

#[test]
fn counted() {
    let mut next = counter();

    assert!(next() == 1 && next() == 2);
}
```

A closure that gives away what it took can only be called once, and is no object at all.

Next: [Loops and generators](iter.md).
