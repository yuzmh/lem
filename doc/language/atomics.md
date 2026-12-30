# Atomics

An `atomic<T>` is a value in memory that several threads can change at once. `T` is an integer, a
`bool` or a pointer of up to 64 bits. A few processors with 32 bits, such as RISC-V, only change 32
at once, and the compiler says so.

```rust
static COUNT: atomic<u32> = atomic::new(0);

fn next() -> u32 {
    COUNT.add(1)
}

#[test]
fn counting() {
    let first = next();

    next();

    assert!(next() == first + 2 && COUNT.load() == first + 3);
}
```

All functions take `&self`. So it can be a `static`, or a field of something that many borrow with
`&`. This is the one kind of memory that changes behind a `&`.

| Function                          | Meaning                                   |
| --------------------------------- | ----------------------------------------- |
| `atomic::new(x)`                  | makes one. It can be used in constants.   |
| `a.load()`                        | the value                                 |
| `a.store(x)`                      | sets it                                   |
| `a.swap(x)`                       | sets it                                   |
| `a.add(x)`, `a.sub(x)`            | adds or subtracts, wrapping around        |
| `a.and(x)`, `a.or(x)`, `a.xor(x)` | changes bits                              |
| `a.min(x)`, `a.max(x)`            | keeps the smaller or the larger one       |
| `a.cas(old, new)`                 | sets it to `new`, but only if it is `old` |
| `atomic::fence(order)`            | orders all memory around it               |

Except for `load` and `store`, those of an atomic return the value from before.

## Order

Each of them can have an order as its last argument. It says what other threads see of the memory
around it:

| Order     | Meaning                                                                                 |
| --------- | --------------------------------------------------------------------------------------- |
| `relaxed` | only this number matters                                                                |
| `acquire` | what comes later stays behind it. For a `load`.                                         |
| `release` | what comes before stays before it. For a `store`.                                       |
| `acqrel`  | both, for what reads and writes                                                         |
| `seqcst`  | also, all threads see all of these in one order. This is what you get without an order. |

Begin without one. A weaker order pays in code that runs very often, such as a counter with
`relaxed`.

## A lock

```rust
struct Lock {
    taken: atomic<bool>,
}

impl Lock {
    fn enter(&self) {
        while self.taken.swap(true, acquire) {}
    }

    fn leave(&self) {
        self.taken.store(false, release);
    }
}

static LOCK: Lock = Lock {
    taken: atomic::new(false),
};

#[test]
fn locks() {
    LOCK.enter();
    assert!(LOCK.taken.load());
    LOCK.leave();
    assert!(!LOCK.taken.load());
}
```

What was written before `leave` is seen by the thread that gets past `enter` after it.

## Changes that need the old value

`cas` tries, and tells what was there. Repeat it until nobody was in between:

```rust
fn double(a: &atomic<u32>) -> u32 {
    let mut old = a.load(relaxed);

    loop {
        let was = a.cas(old, old *% 2);

        if was == old {
            return old;
        }

        old = was;
    }
}

#[test]
fn trying() {
    let a = atomic::new(21u32);

    assert!(double(&a) == 21 && a.load() == 42);
}
```

## Threads

LEM does not make threads. Take them from C, for example with `pthread_create`, and give them memory
through pointers. The compiler cannot see what such a thread borrows, so this part is
`#[unsafe(ffi)]`, and it is your duty that the memory lives long enough.

The [feature](features.md) `atomic` turns all of this off.
