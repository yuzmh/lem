# Features

On this page: turning parts of the language on or off for a scope, such as floats or unsafe code.

## Why

A small processor may have no floats, and you may want to be sure that a whole cask has no unsafe
code. A _feature_ is a part of the language that a scope can turn on or off.

```rust
#![forbid(unsafe)]

fn main() {}
```

`#![...]` with `!` is for what is around it: a file, a module or a block. `#[...]` is for the item
or expression behind it.

## enable, disable, forbid

| Attribute      | Meaning                                       |
| -------------- | --------------------------------------------- |
| `enable(...)`  | on in this scope                              |
| `disable(...)` | off here; a scope inside can turn it on again |
| `forbid(...)`  | off here and in everything inside, for good   |

```rust
#![enable(f16)]

#[test]
fn small_floats() {
    let x: f16 = 1.5;

    assert!(x * 2.0 == 3.0);
}
```

`f16`, `f80` and `f128` are off until something enables them. All other features are on. The list is
in the [reference](../ref/features.md).

```text
#[disable(float)]
fn f() {
    let x = 1.5; // error: `float` is not enabled here
}

fn main() {}
```

## Forbidden stays forbidden

What is forbidden stays so for code that comes from elsewhere: a macro that expands to it, or a
generic function that is used with such a type.

```text
#![forbid(float)]

fn half(x: f32) -> f32 { // error: `float` is forbidden here
    x / 2.0
}

fn main() {}
```

For a whole cask, `cask.lem` has the keys [`enable`, `disable` and `forbid`](../ref/cask.md). A
dependency has its own `cask.lem`, so your choice does not reach into it.

Next: [Constants](consts.md).
