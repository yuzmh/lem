# Tasks

On this page: doing several things in turns, without threads.

## A task is a generator

A _task_ is a generator without values, `impl Iter<()>`. It `yield`s while it waits, and whoever
runs it can do other work then.

```rust
fn steps(n: u32) -> impl Iter<()> {
    for i in 0..n {
        yield ();
    }
}

#[test]
fn run_it() {
    let mut turns = 0;

    for _ in steps(3) {
        turns += 1;
    }

    assert!(turns == 3);
}
```

`yield each` waits for another task to end.

## Running two

To run tasks in turns, call `next` on each until both return `None`.

```rust
fn steps(n: u32) -> impl Iter<()> {
    for i in 0..n {
        yield ();
    }
}

#[test]
fn both() {
    let (mut a, mut b) = (steps(2), steps(3));
    let mut turns = 0;

    loop {
        let first = if let Some(_) = a.next() { true } else { false };
        let second = if let Some(_) = b.next() { true } else { false };

        if !first && !second {
            break;
        }

        turns += 1;
    }

    assert!(turns == 3);
}
```

This loop is a small _executor_. Melo has none of its own, and no `async` or `await`. A real one
asks the system which files are ready before it calls `next`.

The state of a task is a struct that the compiler builds: the variables that live across a `yield`,
and where to go on. It needs no heap.

Next: [Atomics](atomics.md).
