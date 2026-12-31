# Threads

On this page: work on several processors at once.

Nothing here leaves a thread behind. Each function waits for all threads that it began, so they can
borrow what is around them.

## Two things at once

`both(f, g)` runs `f` in a new thread and `g` in this one, and returns what both gave:

```rust
use std::thread;

fn sum(all: &[u64]) -> u64 {
    all.iter().fold(0u64, |so, x| so + *x)
}

#[test]
fn halves() {
    let all = [1u64, 2, 3, 4];
    let (a, b) = thread::both(|| sum(&all[..2]), || sum(&all[2..]));

    same!(a + b, 10);
}
```

A new thread cost 17 microseconds on a Ryzen 5 5500. For less work than that, a loop is faster.

## The same for many

`each(n, f)` runs `f(0)` to `f(n - 1)`, each in a thread of its own. It returns a `Vec` of the
results in this order. `count()` tells how many threads can work at the same time:

```rust
use std::thread;

#[test]
fn squares() {
    let all = thread::each(4, |i| i * i);

    assert!(*all == [0, 1, 4, 9]);
    assert!(thread::count() > 0);
}
```

If the system has no thread left, the work is done without a new one.

## What the compiler refuses

Two threads cannot change the same variable, and none can change what another one reads:

```lem
use std::thread;

fn main() {
    let mut n = 0;

    thread::both(|| n += 1, || n += 1);
    // error: `n` cannot change, because it is borrowed with &mut
}
```

An [`Atomic`](../tour/atomics.md) can change in all of them. What a thread gets and gives needs the
trait [`Send`](../tour/atomics.md#threads), which an [`Rc`](heap.md) does not have.

No thread goes on by itself. Give each one its own part of the work, and put the results together at
the end. Where that is not possible, [make a lock](../tour/atomics.md#a-lock).

Next: [json](json.md).
