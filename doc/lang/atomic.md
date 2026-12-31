# Atomics

An `Atomic<T>` is a value in memory that several threads can change at once. `T` is an integer, a
`bool` or a pointer of up to 64 bits. A few processors with 32 bits, such as RISC-V, only change 32
at once, and the compiler says so.

```rust
static COUNT: Atomic<u32> = Atomic::new(0);

fn next() -> u32 {
    COUNT.add(1, SeqCst)
}

#[test]
fn counting() {
    let first = next();

    next();

    assert!(next() == first + 2 && COUNT.load(SeqCst) == first + 3);
}
```

All functions take `&self`. So it can be a `static`, or a field of something that many borrow with
`&`. This is the one kind of memory that changes behind a `&`.

| Function                                         | Meaning                                   |
| ------------------------------------------------ | ----------------------------------------- |
| `Atomic::new(x)`                                 | makes one. It can be used in constants.   |
| `a.load(how)`                                    | the value                                 |
| `a.store(x, how)`                                | sets it                                   |
| `a.swap(x, how)`                                 | sets it                                   |
| `a.add(x, how)`, `a.sub(x, how)`                 | adds or subtracts, wrapping around        |
| `a.and(x, how)`, `a.or(x, how)`, `a.xor(x, how)` | changes bits                              |
| `a.min(x, how)`, `a.max(x, how)`                 | keeps the smaller or the larger one       |
| `a.cas(old, new, how)`                           | sets it to `new`, but only if it is `old` |
| `core::atomic::fence(how)`                       | orders all memory around it               |

Except for `load` and `store`, those of an atomic return the value from before.

## Order

`how` says what other threads see of the memory around it:

| `Sync`    | Meaning                                           |
| --------- | ------------------------------------------------- |
| `Relaxed` | only this value matters                           |
| `Acquire` | what comes later stays behind it. For a `load`.   |
| `Release` | what comes before stays before it. For a `store`. |
| `AcqRel`  | both, for what reads and writes                   |
| `SeqCst`  | also, all threads see all of these in one order   |

Begin with `SeqCst`. A weaker order pays in code that runs very often, such as a counter with
`Relaxed`. An order that is only known when the program runs is `SeqCst`, too, which promises the
most.

## A lock

```rust
struct Lock {
    taken: Atomic<bool>,
}

impl Lock {
    fn enter(&self) {
        while self.taken.swap(true, Acquire) {}
    }

    fn leave(&self) {
        self.taken.store(false, Release);
    }
}

static LOCK: Lock = Lock {
    taken: Atomic::new(false),
};

#[test]
fn locks() {
    LOCK.enter();
    assert!(LOCK.taken.load(SeqCst));
    LOCK.leave();
    assert!(!LOCK.taken.load(SeqCst));
}
```

What was written before `leave` is seen by the thread that gets past `enter` after it.

## Changes that need the old value

`cas` tries, and tells what was there. Repeat it until nobody was in between:

```rust
fn double(a: &Atomic<u32>) -> u32 {
    let mut old = a.load(Relaxed);

    loop {
        let was = a.cas(old, old *% 2, SeqCst);

        if was == old {
            return old;
        }

        old = was;
    }
}

#[test]
fn trying() {
    let a = Atomic::new(21u32);

    assert!(double(&a) == 21 && a.load(SeqCst) == 42);
}
```

## Threads

LEM does not make threads. Take them from C, for example with `pthread_create`, and give them memory
through pointers. The compiler cannot see what such a thread borrows, so this part is
`#[unsafe(ffi)]`, and it is your duty that the memory lives long enough.

## Your own

`Atomic` is a struct of `core` with the attribute `#[atomic]`. It says that its only field changes
behind a `&`. The rest are [functions of the compiler](ref.md#functions-of-the-compiler), which take
the order as a number from 0 to 4:

```rust
#[atomic]
struct Flag {
    set: bool,
}

impl Flag {
    // Return whether this call was the first one.
    fn first(&self) -> bool {
        !#[unsafe(mem)]
        __swap(&self.set, true, 3)
    }
}

static DONE: Flag = Flag { set: false };

#[test]
fn once() {
    assert!(DONE.first() && !DONE.first());
}
```
