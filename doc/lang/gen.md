# Generators and tasks

## Generators

A function with `yield` returns many values, one after another. Its result is an `impl Iter<T>`,
which is something that `for` can go through. `yield` gives one value, and waits there until the
next one is wanted:

```rust
fn count(n: u32) -> impl Iter<u32> {
    for i in 0..n {
        yield i;
    }
}

#[test]
fn counting() {
    let mut sum = 0;

    for x in count(4) {
        sum += x;
    }

    assert!(sum == 6);
}
```

- A call of `count` runs nothing yet. It only makes the generator.
- `for` runs it up to the next `yield`, again and again, until the function ends.
- `return;` ends it early.

`g.next()` takes one value. It is an `Option`, which is `None` after the end:

```rust
fn evens() -> impl Iter<u64> {
    let mut n = 0u64;

    loop {
        yield n;
        n += 2;
    }
}

#[test]
fn stepping() {
    let mut g = evens();

    g.next();

    match g.next() {
        Some(x) => assert!(x == 2),
        None => panic!(),
    }
}
```

A generator may run forever, as this one does, if the one who asks stops.

## How it is made

The compiler turns the body into a state machine: a struct with the variables that live across a
`yield`, and a number that says where to go on. So a generator

- takes no memory from the heap, and lies where its owner puts it;
- costs a jump for each step, and often nothing at all, when LLVM puts it into the loop;
- ends its variables when it ends itself, also in the middle.

Its parameters are a part of it. What it borrows stays borrowed as long as it is there:

```rust
fn above(a: &[u32], limit: u32) -> impl Iter<u32> {
    for x in a {
        if *x > limit {
            yield *x;
        }
    }
}

#[test]
fn borrowed() {
    let a = [4u32, 9, 2, 7];
    let mut n = 0;

    for x in above(&a, 3) {
        n = n * 10 + x;
    }

    assert!(n == 497);
}
```

## Generators in generators

`yield each` gives all values of another one:

```rust
fn count(from: u32, to: u32) -> impl Iter<u32> {
    for i in from..to {
        yield i;
    }
}

fn both() -> impl Iter<u32> {
    yield each count(1, 3);
    yield 100;
    yield each count(5, 7);
}

#[test]
fn joined() {
    let mut sum = 0;

    for x in both() {
        sum += x;
    }

    assert!(sum == 114);
}
```

The other one is a part of the state of this one, again without the heap. So a generator cannot
contain itself.

## Tasks

A _task_ is an `impl Iter<()>`: it has no values, and yields while it waits for something. Whoever runs it
can do other work then. `yield each` waits for another task:

```rust
#[derive(Copy)]
struct Line {
    at: *mut u32,
}

impl Line {
    fn get(self) -> u32 {
        #[unsafe(mem)]
        *self.at
    }

    fn set(self, x: u32) {
        #[unsafe(mem)]
        {
            *self.at = x;
        }
    }
}

fn until(line: Line, x: u32) -> impl Iter<()> {
    while line.get() != x {
        yield ();
    }
}

fn ping(line: Line) -> impl Iter<()> {
    for i in 0..3 {
        yield each until(line, 0);
        line.set(1);
    }
}

fn pong(line: Line) -> impl Iter<()> {
    for i in 0..3 {
        yield each until(line, 1);
        line.set(0);
    }
}

// Runs two tasks in turns, until both have ended.
#[test]
fn tasks() {
    let mut x = 0u32;
    let line = Line {
        at: &mut x as *mut u32,
    };
    let (mut a, mut b) = (ping(line), pong(line));
    let mut turns = 0;

    loop {
        let first = if let Some(_) = a.next() { true } else { false };
        let second = if let Some(_) = b.next() { true } else { false };

        if !first && !second {
            break;
        }

        turns += 1;
    }

    assert!(line.get() == 0 && turns > 0);
}
```

LEM has no `async` and no `await`: `yield each` is all that is needed. It has no executor either.
The loop above is one. A real one asks the system which files are ready, for example with `epoll`,
before it calls `next`.
