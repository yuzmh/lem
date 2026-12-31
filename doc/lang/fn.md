# Functions and closures

## Functions

```rust
fn power(base: u64, n: u32) -> u64 {
    let mut result = 1;

    for i in 0..n {
        result *= base;
    }

    result
}

fn check(n: u32) {
    if n == 0 {
        return;
    }

    assert!(power(2, n) % 2 == 0);
}

#[test]
fn calls() {
    assert!(power(3, 4) == 81);
    check(0);
    check(5);
}
```

- Each parameter has a type, and the result stands behind `->`. Without it, the result is `()`.
- The result is the last value of the body, or that of a `return`.
- A parameter can change if it is `mut`, as in `fn f(mut n: u32)`. The caller does not see this.
- A function that never returns has the result `never`.
- There are up to 60 parameters.

What the result of a function borrows follows from its body; see [Ownership](own.md#functions).
Attributes say more about a function, such as its [conditions](cond.md) and [effects](effect.md).

A block can have items of its own: functions, types, constants, macros and `use`. They are there in
the whole block, and nowhere else. They do not see the variables around them:

```rust
fn area(w: u32, h: u32) -> u32 {
    const MOST: u32 = 100;

    fn limited(x: u32) -> u32 {
        if x < MOST { x } else { MOST }
    }

    limited(w) * limited(h)
}

#[test]
fn inside() {
    assert!(area(2, 1000) == 200);
}
```

## Functions as values

`fn(A, B) -> C` is the type of a function. Its values are copied, and are as large as a pointer:

```rust
fn double(x: i32) -> i32 {
    x * 2
}

fn negate(x: i32) -> i32 {
    -x
}

fn apply(f: fn(i32) -> i32, x: i32) -> i32 {
    f(x)
}

#[test]
fn values() {
    let all = [double, negate];
    let mut x = 5;

    for f in &all {
        x = apply(*f, x);
    }

    assert!(x == -10);
}
```

A closure that uses nothing around it can become such a value, too.

## Closures

A closure is a function without a name, which can use the variables around it:

```rust
#[test]
fn closures() {
    let n = 10;
    let add = |x| x + n;
    let clamp = |x: u32| -> u32 {
        if x > 9 {
            9
        } else {
            x
        }
    };

    assert!(add(5) == 15 && clamp(20) == 9);
}
```

The types of the parameters follow from the body and the calls, or stand behind `:`. A result with
a type needs a block.

How a closure takes a variable follows from its body:

| The body                          | The variable is        |
| --------------------------------- | ---------------------- |
| reads it, and it can be copied    | copied                 |
| reads it, and it cannot be copied | borrowed with `&`      |
| changes it                        | borrowed with `&mut`   |
| gives it away                     | moved into the closure |

```rust
#[test]
fn counting() {
    let mut n = 0u32;
    let mut add = |by: u32| {
        n += by;
    };

    add(2);
    add(3);

    assert!(n == 5);
}
```

A borrowed variable stays borrowed as long as the closure is used, as with any other reference. So
`n` can be read again after the last call of `add`.

## Closures that leave

A closure that a function returns takes with it what it uses. `impl fn(...)` is its type, and
`Box<dyn fn(...)>` one for several closures, which can also be stored:

```rust
use alloc::box::Box;

fn adder(n: u32) -> impl fn(u32) -> u32 {
    |x| x + n
}

fn counter() -> impl fn() -> u32 {
    let mut n = 0u32;

    || {
        n += 1;
        n
    }
}

fn pick(up: bool, n: u32) -> Box<dyn fn(u32) -> u32> {
    if up {
        return Box::new(|x| x + n);
    }

    Box::new(|x| x - n)
}

#[test]
fn leaving() {
    let mut next = counter();

    next();

    assert!(adder(2)(3) == 5 && next() == 2);
    assert!(pick(true, 1)(5) == 6 && pick(false, 1)(5) == 4);
}
```

One in a `dyn fn` cannot change what it took, and can be called more than once. A closure that uses
a reference still borrows, so it cannot outlive what the reference is for.

## Functions that take functions

Each closure has a type of its own, that nobody can write. A parameter for it has a type in `<>`
with a bound `fn(...)`:

```rust
fn map<T: Copy, F: fn(T) -> T>(a: &mut [T], f: F) {
    for x in a {
        *x = f(*x);
    }
}

fn count<F: fn(u32) -> bool>(n: u32, good: F) -> u32 {
    let mut all = 0;

    for i in 0..n {
        if good(i) {
            all += 1;
        }
    }

    all
}

#[test]
fn taking() {
    let mut a = [1, 2, 3];
    let by = 10;

    map(&mut a, |x| x * by);

    assert!(a[2] == 30 && count(10, |i| i % 3 == 0) == 4);
}
```

The bound also tells the types of the parameters, so `|x|` needs none. The compiler makes one `map`
for each closure, and the call in it costs nothing that a loop written by hand would not.

| Parameter                   | Takes                                                | A call                          |
| --------------------------- | ---------------------------------------------------- | ------------------------------- |
| `f: F` with `F: fn(T) -> U` | functions and all closures                           | is known, and mostly disappears |
| `f: fn(T) -> U`             | functions, and closures that use nothing around them | goes through a pointer          |

## Errors

A function that can fail returns an `Option` or a `Result`. `?` takes the value out, or leaves the
function with what is wrong:

```rust
enum Wrong {
    Empty,
    Digit(u8),
}

fn digit(c: u8) -> Result<u32, Wrong> {
    if c >= '0' && c <= '9' {
        Ok((c - '0') as u32)
    } else {
        Err(Digit(c))
    }
}

fn number(text: &[u8]) -> Result<u32, Wrong> {
    if text.len() == 0 {
        return Err(Empty);
    }

    let mut n = 0;

    for c in text {
        n = n * 10 + digit(*c)?;
    }

    Ok(n)
}

#[test]
fn trying() {
    match number(&['4', '2']) {
        Ok(n) => assert!(n == 42),
        Err(_) => panic!(),
    }
    match number(&['4', 'x']) {
        Err(Digit(c)) => assert!(c == 'x'),
        _ => panic!(),
    }
}
```

If the function returns another type of errors, `?` makes one with the trait `From`:

```rust
struct Small(u8);

enum Wrong {
    Size(u8),
    Other,
}

impl From<Small> for Wrong {
    fn from(x: Small) -> Self {
        Wrong::Size(x.0)
    }
}

fn small(x: u8) -> Result<u8, Small> {
    if x < 10 { Err(Small(x)) } else { Ok(x) }
}

fn next(x: u8) -> Result<u32, Wrong> {
    Ok(small(x)? as u32 + 1)
}

#[test]
fn converted() {
    assert!(matches!(next(5), Err(Wrong::Size(5))) && matches!(next(20), Ok(21)));
}
```

`?` needs an enum with the attribute `#[try]`, which has two variants: the first one is good, and
the second one leaves. The function returns the same enum, with the same type of errors. Write your
own if the names of `core` do not fit:

```rust
#[try]
enum Found {
    Yes(usize),
    No,
}

fn at(a: &[u8], x: u8) -> Found {
    for i in 0..a.len() {
        if a[i] == x {
            return Yes(i);
        }
    }

    No
}

fn after(a: &[u8], x: u8) -> Found {
    Yes(at(a, x)? + 1)
}

#[test]
fn own() {
    match after(&[5, 6, 7], 6) {
        Yes(i) => assert!(i == 2),
        No => panic!(),
    }
}
```

`main` can return a `Result<(), E>`, too. The program ends with the status 1 then if it fails.

A mistake in the program itself is no error of this kind. It ends the program with `panic!()`, or
with an [`assert!`](cond.md) that fails. Nothing can catch this.

## Values for loops

`for x in v` works for each type with the trait `Iter`, whose function `next` returns such an enum:

```rust
struct Down {
    n: u32,
}

impl Iter<u32> for Down {
    fn next(&mut self) -> Option<u32> {
        if self.n == 0 {
            return None;
        }

        self.n -= 1;
        Some(self.n)
    }
}

#[test]
fn iterating() {
    let mut sum = 0;

    for x in (Down { n: 4 }) {
        sum += x;
    }

    assert!(sum == 6);
}
```

The parentheses are needed, as `{` would begin the body of the loop. A [generator](gen.md) is often
shorter.

The bound `G: Iter<T>` takes all that `for` can go through: ranges, slices, generators and types with
`Iter`. It also tells what `T` is:

```rust
fn total<G: Iter<T>, T: Default>(all: G) -> T {
    let mut sum = T::default();

    for x in all {
        sum = sum + x;
    }

    sum
}

fn three() -> impl Iter<f64> {
    yield 0.5;
    yield 1.0;
    yield 2.0;
}

#[test]
fn totals() {
    assert!(total(0..5) == 10 && total(three()) == 3.5);
}
```

[`core::iter`](core.md#modules) has many such functions.
