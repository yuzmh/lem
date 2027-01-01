# Forbid and enable

On this page: rules for a function, a file or a whole cask, such as "no floats" or "no memory from
the heap".

## Why

A small processor may have no unit for floats. A handler of an interrupt must not wait for memory.
A stack of 2 KB has no room for a function that calls itself. Such rules are easy to break by
accident, often three calls away. Melo checks them for you:

```rust
#[forbid(alloc, float)]
fn tick(count: u32) -> u32 {
    count +% 1
}

#[test]
fn ticks() {
    assert!(tick(1) == 2);
}
```

## forbid

`#[forbid(...)]` stands before a function, an `impl` or a module. `#![forbid(...)]`, with `!`, holds
for the file that it is in.

| Name        | What is not allowed                                             |
| ----------- | --------------------------------------------------------------- |
| `unsafe`    | [unsafe code](unsafe.md)                                        |
| `asm`       | [inline assembly](asm.md)                                       |
| `float`     | computing with floats                                           |
| `alloc`     | taking memory from the heap                                     |
| `panic`     | ending the program, as an overflow or an index out of bounds do |
| `recursion` | a function that calls itself, also through others               |

The last four look at what a function _does_, and so at all that it calls:

```melo
fn half(x: u32) -> u32 {
    (x as f32 / 2.0) as u32
}

#[forbid(float)]
fn step(x: u32) -> u32 { // error: `step` may use floats, which is forbidden here
    half(x) + 1
}

fn main() {
    step(4);
}
```

The error also shows the line with the float. What only runs while compiling is allowed, so a table
can still be computed with floats:

```rust
#![forbid(float)]

const fn scaled(x: f64) -> u32 {
    (x * 1000.0) as u32
}

const LIMIT: u32 = scaled(0.25);

#[test]
fn limits() {
    assert!(LIMIT == 250);
}
```

Nothing inside a scope can allow again what the scope forbids. Tests are free to do all but `unsafe`
and `asm`.

A function that is only known at run time, or of another language, counts as one that may take
memory and end the program. `#[no_alloc]` and `#[no_panic]` on an `extern` function promise that it
does not. Melo cannot tell whether such a function uses floats or comes back to its caller.

## enable

`f16`, `f80` and `f128` are not on all processors: some compute with them in slow functions, and
`f80` only exists on x86. A file says that it wants them:

```rust
#![enable(f16)]

#[test]
fn small() {
    let x: f16 = 1.5;

    assert!(x * 2.0 == 3.0);
}
```

## For a whole cask

`cask.melo` has both as [keys](../ref/cask.md):

```ini
name = blink
target = none/thumbv7m
forbid = float alloc recursion
```

They hold for the code of this cask, with all that it calls. Another cask that it needs has its own.

Next: [Inline assembly](asm.md).
