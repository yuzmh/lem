# Loops and generators

On this page: what `for` can go through, and a function that gives one value after another.

## Generators

A function with `yield` is a _generator_. It returns many values, one at a time, and waits in
between. Its result type is `impl Iter<T>`.

```rust
fn count(n: u32) -> impl Iter<u32> {
    for i in 0..n {
        yield i;
    }
}

#[test]
fn sums() {
    let mut sum = 0;

    for x in count(4) {
        sum += x;
    }

    assert!(sum == 6);
}
```

Calling `count` runs nothing yet. The loop runs it up to the next `yield` each time, until the body
ends. `return;` ends it early. This needs no heap.

## Forever

A generator may loop without end, as long as the one who asks stops.

```rust
fn evens() -> impl Iter<u64> {
    let mut n = 0;

    loop {
        yield n;
        n += 2;
    }
}

#[test]
fn some_evens() {
    let mut sum = 0;

    for x in evens() {
        if x > 6 {
            break;
        }

        sum += x;
    }

    assert!(sum == 12);
}
```

## next

`g.next()` takes one value, as an `Option`. It is `None` when the generator has ended. The variable
has to be `mut`, since it moves on.

```rust
fn two() -> impl Iter<u32> {
    yield 1;
    yield 2;
}

#[test]
fn one_by_one() {
    let mut g = two();

    assert!(g.next() == Some(1) && g.next() == Some(2) && g.next() == None);
}
```

## yield each

`yield each g` yields all the values of another generator.

```rust
fn upto(n: u32) -> impl Iter<u32> {
    for i in 0..n {
        yield i;
    }
}

fn twice() -> impl Iter<u32> {
    yield each upto(2);
    yield each upto(2);
}

#[test]
fn both() {
    let mut n = 0;

    for x in twice() {
        n = n * 10 + x;
    }

    assert!(n == 101);
}
```

## Borrowing

A generator holds its parameters, so what it borrows stays borrowed while it is used.

```rust
fn above(all: &[u32], limit: u32) -> impl Iter<u32> {
    for x in all {
        if *x > limit {
            yield *x;
        }
    }
}

#[test]
fn filtered() {
    let a = [4u32, 9, 2, 7];
    let mut n = 0;

    for x in above(&a, 3) {
        n = n * 10 + x;
    }

    assert!(n == 497);
}
```

It cannot yield a reference into its own variables, since they move with the generator:

```melo
fn f() -> impl Iter<&u32> {
    let x = 1;

    yield &x; // error: this borrows `x` of the generator, which can move at a `yield`
}

fn main() {
    for v in f() {}
}
```

## Your own loop values

A type can be looped over when it implements `Iter<T>`, with `next` returning `Option<T>`.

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
fn counting_down() {
    let mut sum = 0;

    for x in (Down { n: 4 }) {
        sum += x;
    }

    assert!(sum == 6);
}
```

The parentheses keep `{` from being read as the body of the loop.

## Loops over your own container

`#[each]` before a function without other parameters says that `for` calls it. Its `self` tells for
what: `&self` for `for x in &list`, `&mut self` for `&mut list`, and `self` for the list itself.

```rust
struct Team {
    names: [&str; 2],
}

impl Team {
    #[each]
    fn iter(&self) -> impl Iter<&str> {
        for x in &self.names {
            yield *x;
        }
    }
}

#[test]
fn members() {
    let team = Team { names: ["Ada", "Alan"] };
    let mut letters = 0;

    for name in &team {
        letters += name.len();
    }

    assert!(letters == 7);
}
```

## Functions over generators

What implements `Iter<T>`, as each generator and each range, also has the functions with a body of
this trait. Those that give a generator compute nothing before somebody asks.

```rust
#[test]
fn odd_squares() {
    let sum = (0..6).filter(|x| *x % 2 == 1).map(|x| x * x).sum();

    assert!(sum == 35);
}
```

The bound `G: Iter<T>` takes anything that `for` can go through: a borrowed list too, and `&mut g`,
which leaves the values that nobody took in `g`.

```rust
fn biggest<G: Iter<u32>>(all: G) -> u32 {
    let mut most = 0;

    for x in all {
        if x > most {
            most = x;
        }
    }

    most
}

#[test]
fn best() {
    assert!(biggest(0u32..5) == 4);
}
```

The `u32` is written because a range does not take its type from the bound.

Next: [Objects](objects.md).
