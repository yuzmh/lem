# Threads

Work on several processors at once. `std::thread` starts threads, and [`std::sync`](sync.md) has
what they share.

```rust
use std::thread;

#[test]
fn halves() {
    let all = [1u64, 2, 3, 4];
    let sum = |part: &[u64]| part.iter().fold(0u64, |so, x| so + *x);
    let (a, b) = thread::both(|| sum(&all[..2]), || sum(&all[2..]));

    same!(a + b, 10);
}
```

No thread stays behind: `both` and `each` wait for all they began, so these can borrow what is
around them.

## Functions

| Function     | What it does                                           | Returns          |
| ------------ | ------------------------------------------------------ | ---------------- |
| `both(f, g)` | runs `f` in a new thread and `g` in this one           | both results     |
| `each(n, f)` | runs `f(0)` to `f(n - 1)`, each in a thread of its own | a `Vec` in order |
| `deep(n, f)` | runs `f` with a stack of `n` bytes                     | its result       |
| `count()`    | how many threads can work at the same time             | a number over 0  |

```rust
use std::thread;

fn main() {
    let all = thread::each(4, |i| i * i);

    println!("{all}");
}
```

```text
[0, 1, 4, 9]
```

If the system has no thread left, the work is done without a new one.

## What the compiler refuses

Two threads cannot change the same variable, and none can change what another one reads:

```melo
use std::thread;

fn main() {
    let mut n = 0;

    thread::both(|| n += 1, || n += 1);
    // error: `n` cannot change, because it is borrowed with &mut
}
```

What a thread gets and gives needs the trait [`Send`](../tour/atomics.md#threads), which an
[`Rc`](heap.md) does not have. Threads change the same value through an
[`Atomic`](../tour/atomics.md) or a [`Lock`](sync.md#lock).

## Costs

A new thread cost 18 microseconds on a Ryzen 5 5500. For less work than that, a loop is faster.
Split work into as many parts as `count()` says.

## Systems

The threads are pthreads, and those of Windows. WASI has no threads: there `both` and `each` run
their functions one after another, and what would wait for another thread ends the program. So do
not use a [`Barrier`](sync.md#barrier) there.

Next: [Sharing](sync.md).
