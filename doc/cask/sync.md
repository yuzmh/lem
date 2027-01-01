# Sharing

What threads share: locks, values made once, channels and barriers. They are in `std::sync`, and
who waits sleeps.

```rust
use std::{sync::Lock, thread};

#[test]
fn counting() {
    let total = Lock::new(0);

    thread::each(8, |_| for _ in 0..1000 { *total.lock() += 1; });

    same!(*total.lock(), 8000);
}
```

| Type         | What it is                                    |
| ------------ | --------------------------------------------- |
| `Lock<T>`    | a value that one thread at a time can have    |
| `RwLock<T>`  | many read it at once, or one changes it       |
| `Once<T>`    | a value made when first asked for             |
| `Channel<T>` | values from any thread to any other, in order |
| `Barrier`    | threads wait until all have come              |

## Lock

| Function       | What it does                                  |
| -------------- | --------------------------------------------- |
| `Lock::new(v)` | makes one                                     |
| `lock()`       | waits for its turn, and returns a guard       |
| `try_lock()`   | the guard, or `None` if another thread has it |

A `Guard` stands for the value, and the turn ends with it. A guard that a statement makes on its way
ends with the statement, as in `*total.lock() += 1`. One made for an `if` or a `match` stays until
the end of it. A thread that asks for a lock while it has it waits for ever.

The guard stays in its thread, and what it gives cannot be used after it:

```melo
use std::sync::Lock;

fn main() {
    let all = Lock::new(5);
    let r;

    {
        let turn = all.lock();

        r = &*turn;
    } // error: `turn` cannot change, because it is borrowed

    println!("{r}");
}
```

## RwLock

`read()` gives a `Reading`, and `write()` a `Writing`. Many can read at once; a writer has it
alone. Who wants to write comes before those that ask to read later. A thread that reads and asks
to write waits for ever.

```rust
use alloc::Vec;
use std::{sync::RwLock, thread};

#[test]
fn many_readers() {
    let all = RwLock::new(Vec::new());

    thread::each(4, |i| {
        all.write().push(i);
        assert!(all.read().len() >= 1);
    });

    same!(all.read().len(), 4);
}
```

It costs more than a `Lock`, so use it only where reads are long and many.

## Once

`get(f)` gives the value, and calls `f` to make it the first time. Other threads wait while it is
made. It can be a `static`, and never ends what it holds.

```rust
use alloc::Str;
use std::sync::Once;

static NAME: Once<Str> = Once::new();

#[test]
fn made_once() {
    same!(*NAME.get(|| Str::from("lemon")), "lemon");
    same!(*NAME.get(|| Str::from("lime")), "lemon");
}
```

## Channel

| Function              | What it does                                             |
| --------------------- | -------------------------------------------------------- |
| `Channel::new()`      | takes as many values as there is memory for              |
| `Channel::bounded(n)` | holds `n`, and `send` waits while it is full             |
| `send(x)`             | adds at the end; `false` if it is closed, and `x` ends   |
| `recv()`              | waits for the oldest value; `None` once closed and empty |
| `try_recv()`          | the oldest value, or `None` if there is none now         |
| `close()`             | says that no more comes, and wakes those that wait       |

```rust
use std::{sync::Channel, thread};

#[test]
fn squares() {
    let numbers = Channel::bounded(16);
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

A channel without a limit never makes `send` wait, so two threads cannot wait for each other, but a
fast sender fills the memory. A bounded one slows the sender, and can deadlock if each side waits
for the other.

## Barrier

`Barrier::new(n)` is a meeting point: each of `n` threads that calls `wait` sleeps until all have.
`wait` is `true` for one of them, the last. It can be used again. All `n` must run at the same
time, so use it with `thread::each(n, ..)` of the same `n`.

```rust
use std::{sync::Barrier, thread};

#[test]
fn rounds() {
    let meet = Barrier::new(4);
    let last = Atomic::new(0u32);

    thread::each(4, |_| {
        for _ in 0..10 {
            if meet.wait() {
                last.add(1, SeqCst);
            }
        }
    });

    same!(last.load(SeqCst), 10);
}
```

## What they cost

On a Ryzen 5 5500, on Linux, with `-o max`:

| What                                         | Time    |
| -------------------------------------------- | ------- |
| `lock` and unlock that nobody else wants     | 3.8 ns  |
| `get` of a `Once` that has its value         | 0.5 ns  |
| `send` and `recv` of a number in one thread  | 9 ns    |
| a number through a channel to another thread | 35 ns   |
| there and back again, when the other sleeps  | 5000 ns |

## Systems

Who waits uses what the system has: a futex on Linux and OpenBSD, `_umtx_op` on FreeBSD,
`__ulock_wait` on Apple's, a condition variable on Windows and elsewhere. These are tested on Linux
and, with Wine, on Windows.

Next: [The network](net.md).
