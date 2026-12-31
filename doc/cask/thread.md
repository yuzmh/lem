# Threads

On this page: work on several processors at once, and what threads share.

No thread stays behind. `both` and `each` wait for all threads that they began, so these can borrow
what is around them.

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

A new thread cost 18 microseconds on a Ryzen 5 5500. For less work than that, a loop is faster.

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

What a thread gets and gives needs the trait [`Send`](../tour/atomics.md#threads), which an
[`Rc`](heap.md) does not have. Threads change the same value through an
[`Atomic`](../tour/atomics.md) or a `Lock`.

## Lock

A `Lock<T>` is a value that one thread at a time can have. `lock()` waits for its turn and returns a
guard, which stands for the value. The turn ends with the guard. `try_lock()` returns `None` in
place of waiting.

```rust
use std::thread::{self, Lock};

#[test]
fn counting() {
    let total = Lock::new(0);

    thread::each(8, |_| for _ in 0..1000 { *total.lock() += 1; });

    let n = { *total.lock() };

    same!(n, 8000);
}
```

A guard that a statement makes on its way ends with the statement, as in `*total.lock() += 1`. One
that is made in a `let`, or in the condition of an `if` or a `match`, stays until the end of that
block. Put it into a block of its own, as `n` above, or the next `lock()` waits for ever. A thread
that asks for a lock while it has it waits for ever, too.

The guard stays in its thread, and what it gives cannot be used after it:

```lem
use std::thread::Lock;

fn main() {
    let all = Lock::new(5);
    let r;

    {
        let turn = all.lock();

        r = &*turn;
    } // error: `turn` cannot change, because it is borrowed

    println!(*r);
}
```

## Once

A `Once<T>` is a value that is made when somebody asks for it first. All later calls get the same
one, also from other threads, which wait while it is made. It can be a `static`:

```rust
use alloc::Str;
use std::thread::{Lock, Once};

static NAME: Once<Str> = Once::new();
static SEEN: Once<Lock<u32>> = Once::new();

#[test]
fn made_once() {
    same!(&**NAME.get(|| Str::from("lemon")), "lemon");
    same!(&**NAME.get(|| Str::from("lime")), "lemon");

    *SEEN.get(|| Lock::new(0)).lock() += 1;
}
```

A `Once` never ends what it holds, so it is meant for a `static`.

## Channel

A `Channel<T>` takes values from any thread to any other, in the order in which they were sent.

| Function  | What it does                                                            |
| --------- | ----------------------------------------------------------------------- |
| `send(x)` | adds `x` at the end; `false` if the channel is closed, and `x` ends     |
| `recv()`  | waits for the oldest value; `None` once the channel is closed and empty |
| `close()` | says that no more comes                                                 |

```rust
use std::thread::{self, Channel};

#[test]
fn squares() {
    let numbers = Channel::new();
    let (_, sum) = thread::both(
        || {
            for n in 1..=100u32 {
                numbers.send(n * n);
            }

            numbers.close();
        },
        || {
            let mut sum = 0;

            while let Some(n) = numbers.recv() {
                sum += n;
            }

            sum
        },
    );

    same!(sum, 338350);
}
```

A channel grows as far as there is memory, so `send` never waits, and two threads cannot wait for
each other. A sender that is much faster than its receiver fills the memory.

## What they cost

On a Ryzen 5 5500, on Linux, with `-o max`:

| What                                         | Time    |
| -------------------------------------------- | ------- |
| `lock` and unlock that nobody else wants     | 3.8 ns  |
| `get` of a `Once` that has its value         | 0.5 ns  |
| `send` and `recv` of a number in one thread  | 9 ns    |
| a number through a channel to another thread | 35 ns   |
| there and back again, when the other sleeps  | 5000 ns |

A thread that waits sleeps and does not use its processor.

## Systems

The threads are those of the system: pthreads, and those of Windows. Who waits uses what the system
has for it: a futex on Linux and OpenBSD, `_umtx_op` on FreeBSD, `__ulock_wait` on Apple's, a
condition variable on Windows and elsewhere. These are tested on Linux and, with Wine, on Windows.

WASI has no threads. There `both` and `each` run their functions one after another, and what would
wait for another thread ends the program.

Next: [json](json.md).
