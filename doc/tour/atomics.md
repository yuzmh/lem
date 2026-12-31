# Atomics

On this page: memory that several threads change at once.

## Atomic

An `Atomic<T>` can be changed by several threads at the same time. `T` is an integer, a `bool` or a
pointer of up to 64 bits.

```rust
static COUNT: Atomic<u32> = Atomic::new(0);

#[test]
fn counting() {
    COUNT.add(1, SeqCst);
    COUNT.add(1, SeqCst);

    assert!(COUNT.load(SeqCst) == 2);
}
```

All functions take `&self`, so an atomic can be a `static`, or a field of something that many
borrow. It is the one kind of memory that changes behind a `&`.

## Functions

| Function                                         | What it does                          |
| ------------------------------------------------ | ------------------------------------- |
| `Atomic::new(x)`                                 | makes one; also in constants          |
| `a.load(how)`, `a.store(x, how)`                 | reads or sets the value               |
| `a.swap(x, how)`                                 | sets it, returns the old one          |
| `a.add(x, how)`, `a.sub(x, how)`                 | wraps around, returns the old one     |
| `a.and(x, how)`, `a.or(x, how)`, `a.xor(x, how)` | changes bits, returns the old one     |
| `a.min(x, how)`, `a.max(x, how)`                 | keeps the smaller or larger one       |
| `a.cas(old, new, how)`                           | sets `new` only if the value is `old` |
| `core::atomic::fence(how)`                       | orders all memory around it           |

`cas` returns what was there.

## Order

`how` says what other threads see of the memory around the access.

| `how`     | Meaning                                         |
| --------- | ----------------------------------------------- |
| `Relaxed` | only this value matters                         |
| `Acquire` | what comes later stays behind it; for a `load`  |
| `Release` | what came before stays before it; for a `store` |
| `AcqRel`  | both, for operations that read and write        |
| `SeqCst`  | also: all threads see all of these in one order |

Begin with `SeqCst`. A weaker order pays only in code that runs very often. These are the values of
the enum `Sync`.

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

static LOCK: Lock = Lock { taken: Atomic::new(false) };

#[test]
fn locks() {
    LOCK.enter();
    assert!(LOCK.taken.load(SeqCst));

    LOCK.leave();
    assert!(!LOCK.taken.load(SeqCst));
}
```

`enter` spins until the value was `false`. What is written before `leave` is seen by the next one to
get past `enter`.

## cas in a loop

`cas` tries to replace a value, and tells what was there. Repeat until nobody was in between.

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
fn doubled() {
    let a = Atomic::new(21u32);

    assert!(double(&a) == 21 && a.load(SeqCst) == 42);
}
```

## Threads

LEM does not make threads. Take them from C, such as `pthread_create`, and give them memory through
pointers. The compiler cannot see what such a thread borrows, so keeping the memory alive is your
duty.

What it can check is a type. One that other threads can have has the trait `Send`, by itself if all
that is in it does. Raw pointers and objects do not have it, and atomics always do. Ask for it with
a bound:

```rust
fn start<F: fn() + Send>(f: F) {
    f();
}

#[test]
fn started() {
    let x = 3;

    start(|| assert!(x == 3));
}
```

For a type with a pointer, an `impl` promises that other threads can have it, as long as they can
have what is in its `<>`. A `static` is there for all threads, so its type needs `Send` too.

```rust
struct List<T> {
    first: *mut T,
}

#[unsafe(mem)]
impl Send for List<T> {}

fn give<T: Send>(x: T) -> T {
    x
}

#[test]
fn given() {
    let all = give(List::<u32> { first: core::ptr::null_mut() });

    assert!(all.first as usize == 0);
}
```

Some 32-bit processors, such as RISC-V, only change 32 bits at once, and the compiler says so.

## Your own atomic type

`Atomic` is a struct of `core` with `#[atomic]`, which says that its one field changes behind a `&`.
Its functions use the [functions of the compiler](../ref/native.md#atomics), with the order as a
number from 0 to 4.

```rust
#[atomic]
struct Flag {
    set: bool,
}

impl Flag {
    // Whether this call was the first one.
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

Next: [Assembly](asm.md).
