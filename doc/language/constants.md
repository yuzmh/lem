# Constants

A `const` is a value that the compiler computes. A `static` is one that also has a place in memory:

```rust
const fn power(base: u64, n: u32) -> u64 {
    let mut result = 1u64;

    for i in 0..n {
        result *= base;
    }

    result
}

const BIG: u64 = power(3, 20);
static PRIMES: [u32; 5] = [2, 3, 5, 7, 11];

#[test]
fn constants() {
    let zeros = [0u8; power(2, 5) as usize];

    assert!(BIG == 3486784401 && PRIMES[4] == 11 && zeros.len() == 32);
}
```

- Both need a type.
- A `const` is copied to each place that uses it. A `static` is there once, and a reference to it is
  always valid. Use it for tables.
- Neither can change. For memory that changes, make a `static` with an [`atomic`](atomics.md).
- Constants can use each other in any order, but not themselves.

They can stand in a pattern, as the length of an array, and as a number in `<>`.

## Functions for constants

A `const fn` can run in the compiler, and in the program as well. It has loops, structs, traits and
calls of other `const fn`:

```rust
const fn table() -> [u8; 256] {
    let mut t = [0u8; 256];

    for i in 0usize..256 {
        let mut n = 0u8;

        for bit in 0u32..8 {
            n += (i >> bit) as u8 & 1;
        }

        t[i] = n;
    }

    t
}

static BITS: [u8; 256] = table();

fn ones(x: u16) -> u32 {
    BITS[(x & 255) as usize] as u32 + BITS[(x >> 8) as usize] as u32
}

#[test]
fn counted() {
    assert!(ones(0xff01) == 9);
}
```

It cannot do what has no meaning in the compiler:

- go through a pointer, call C, or use assembly;
- read or change a `static` that can change.

What would end the program is an error with the place where it happened:

```text
const OVER: u8 = add(200, 100);
const fn add(a: u8, b: u8) -> u8 { a + b } // error: this overflows while the program is compiled
```

## Limits

A computation has a limit of 50 million steps, 64 MB of memory, and 1000 calls inside of one
another. The limits are counted and not timed, and there is no input. So the result is the same on
each computer. [Macros](macros.md) run in the same engine.
