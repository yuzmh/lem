# Features

A _feature_ is a part of the language that a scope can turn on or off. This keeps code for a small
processor free of floats, or a package free of unsafe code.

| Feature              | What needs it                                     | At first |
| -------------------- | ------------------------------------------------- | -------- |
| `f16`, `f80`, `f128` | these types                                       | off      |
| `float`              | all floats                                        | on       |
| `range`              | `for` over numbers, and `range<T>`                | on       |
| `generic`            | functions with `<>`                               | on       |
| `macro`              | calls of macros                                   | on       |
| `simd`               | `simd<T, N>`                                      | on       |
| `atomic`             | `atomic<T>`                                       | on       |
| `mem`, `ffi`, `asm`  | the [capabilities](effects.md#unsafe) of `unsafe` | on       |
| `unsafe`             | a name for these three                            | on       |

Three attributes change them:

| Attribute      | Meaning                                                 |
| -------------- | ------------------------------------------------------- |
| `enable(...)`  | on in this scope                                        |
| `disable(...)` | off in this scope. A scope inside can turn it on again. |
| `forbid(...)`  | off in this scope and all inside of it, for good        |

```rust
#![enable(f16)]
#![forbid(asm)]

#[enable(f128)]
fn third() -> f64 { (1.0f128 / 3.0) as f64 }

#[disable(float)]
fn double(x: u32) -> u32 { x * 2 }

#[test]
fn features() {
    let x: f16 = 1.5;

    assert!(x * 2.0 == 3.0 && third() == 1.0 / 3.0 && double(2) == 4);
}
```

`#![...]` with a `!` is for what is around it: a file, a module or a block. `#[...]` is for the item
or the expression behind it. For the whole package, `package.lem` has the keys [`enable`, `disable`
and `forbid`](../tool/package.md#keys).

## Forbidden is forbidden

What is forbidden stays so in all code that comes from elsewhere:

- A macro that expands to something forbidden is an error where it is called.
- A generic function that is used with a type such as `f64` is an error where floats are forbidden.
- `enable` of a forbidden feature is an error.

```text
#![forbid(ffi)]

#[enable(ffi)] // error: `ffi` is forbidden by a scope around this
fn sneaky() {}
```

A dependency has its own `package.lem`, so what you forbid does not reach into it.
