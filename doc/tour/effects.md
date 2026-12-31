# Effects

On this page: promises about what a function does besides returning a value.

## Promises

Three attributes promise that a function lacks an _effect_. The compiler verifies them through all
calls.

| Attribute  | The function does not                                       |
| ---------- | ----------------------------------------------------------- |
| `pure`     | change memory of others, or do what the compiler cannot see |
| `no_alloc` | take memory from the heap                                   |
| `no_panic` | end the program                                             |

```rust
#[pure]
#[no_alloc]
#[no_panic]
fn mean(a: u32, b: u32) -> u32 {
    (a & b) +% ((a ^ b) >> 1)
}

#[test]
fn means() {
    assert!(mean(4, 8) == 6);
}
```

A promise is part of the interface: a later change that breaks it is an error.

```text
#[pure]
fn set(x: &mut u32) { // error: `set` may change memory of others
    *x = 1;
}

fn main() {}
```

The message stands at the attribute. `no_alloc` names the call that allocates:

```text
#[no_alloc]
fn list() -> usize { // error: `list` may allocate memory
    alloc::vec!(1).len()
}

fn main() {}
```

You need not write anything for other functions: the compiler finds their effects from their bodies.

## Functions of C

The compiler cannot look into a function of C, so it assumes every effect. An attribute on the
declaration is your promise, and the compiler trusts it.

```rust
extern "C" {
    #[pure, no_alloc, no_panic]
    fn abs(x: i32) -> i32;
}

#[pure]
fn distance(a: i32, b: i32) -> i32 {
    #[unsafe(ffi)]
    abs(a - b)
}

#[test]
fn trusted() {
    assert!(distance(3, 10) == 7);
}
```

`#[unsafe(ffi)]` is on the [next page](unsafe.md).

## must_use

`#[must_use]` on a function or a type makes a warning of a result that nobody uses.

```text
#[must_use]
fn one() -> u32 {
    1
}

fn main() {
    one(); // warning: nobody uses this `u32`; use `let _ = ...` if this is right
}
```

Next: [Unsafe code](unsafe.md).
