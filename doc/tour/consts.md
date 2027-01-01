# Constants

On this page: values that the compiler computes.

## const and static

A `const` is a value the compiler computes, and copies wherever it is used. It needs a type.

```rust
const LIMIT: u32 = 10 * 10;

#[test]
fn limit() {
    let zeros = [0u8; LIMIT as usize];

    assert!(zeros.len() == 100);
}
```

A `static` is computed the same way, but lives once in memory, so a reference to it stays valid. Use
it for tables.

```rust
static PRIMES: [u32; 5] = [2, 3, 5, 7, 11];

#[test]
fn primes() {
    let first = &PRIMES[0];

    assert!(*first == 2 && PRIMES[4] == 11);
}
```

Neither can change. For memory that changes, make a `static` with an [`Atomic`](atomics.md).

If only one thread is there, as on a bare processor, `static mut` is memory that can be assigned.
Nobody checks who else uses it, so each use needs `#[unsafe(mem)]`:

```rust
static mut TICKS: u32 = 0;

#[unsafe(mem)]
fn tick() -> u32 {
    #[unsafe(mem)]
    {
        TICKS += 1;
        TICKS
    }
}

#[test]
fn ticks() {
    #[unsafe(mem)]
    assert!(tick() == 1 && tick() == 2);
}
```

## const fn

A `const fn` can run in the compiler as well as in the program. It may have loops, structs and calls
of other `const fn`.

```rust
const fn power(base: u64, n: u32) -> u64 {
    let mut result = 1;

    for i in 0..n {
        result *= base;
    }

    result
}

const BIG: u64 = power(3, 20);

#[test]
fn big() {
    assert!(BIG == 3486784401);
}
```

It cannot go through a pointer, call C, use assembly, or touch a `static` that changes.

## Errors happen early

What would end the program is an error, at the place where it happened.

```melo
const fn add(a: u8, b: u8) -> u8 {
    a + b // error: this overflows while the program is compiled
}

const OVER: u8 = add(200, 100);

fn main() {}
```

## Limits

A computation may take 50 million steps and 64 MB of memory, which calls inside each other use as
well. The limits are counted, not timed, so every computer gives the same result.

```melo
const fn spin() -> u32 {
    let mut n = 0u32;

    loop {
        n +%= 1;
    }
}

const X: u32 = spin(); // error: this takes too many steps while the program is compiled

fn main() {}
```

Next: [Macros](macros.md).
