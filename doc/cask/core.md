# core

On this page: the names every program has, and `Option` and `Result`.

`core` is what a program has without a line in `cask.melo`. It is written in Melo, takes no memory
and needs no library for C.

## Names without a use

| Names                                       | What they are                                                                 |
| ------------------------------------------- | ----------------------------------------------------------------------------- |
| `Option Result Ordering`                    | [missing](#option), [failed](#result), what `<=>` gives                       |
| `Copy Clone Default Equal Order Hash Debug` | traits with [derives](../tour/derives.md)                                     |
| `Drop Iter From`                            | [`drop`](../tour/drop.md), [`for`](../tour/iter.md), [`?`](../tour/errors.md) |
| `Add` to `Shr`, `Neg Not Index Deref` ...   | [operators](../tour/operators.md)                                             |
| `Atomic`, `Sync`, `Range`                   | [atomics](../tour/atomics.md), what `a..b` is as a value                      |
| `Parse`, `Write`                            | what a text can become, and where one can go                                  |
| `write! writeln!`                           | [writing](text.md#writing)                                                    |
| `todo! matches!`                            | code not written yet, and whether a value fits a pattern                      |
| `swap replace`                              | exchange two places, or put a value into one                                  |

Everything else is named by its module, such as `core::mem::take`.

## Option

`Option<T>` is `Some(x)` or `None`; see [errors](../tour/errors.md).

| Method                   | Result                                         |
| ------------------------ | ---------------------------------------------- |
| `is_some()`, `is_none()` | whether there is a value                       |
| `get()`                  | the value; ends the program if there is none   |
| `or(x)`, `or_default()`  | the value, or `x`, or the default              |
| `or_else(f)`             | the value, or what `f` returns                 |
| `map(f)`, `and_then(f)`  | changes the value, `and_then` with an `Option` |
| `filter(f)`              | `None` if `f` says no                          |
| `as_ref()`, `as_mut()`   | an `Option` of a reference                     |
| `take()`                 | takes it out, and leaves `None`                |
| `ok_or(e)`               | a `Result`, with `e` for `None`                |
| `ok_or_else(f)`          | the same, with `f()` made only for `None`      |

```rust
#[test]
fn options() {
    let x: Option<u32> = Some(4);

    same!(x.map(|n| n * 2), Some(8));
    same!(x.filter(|n| *n > 5), None);
    same!(x.and_then(|n| if n > 1 { Some(n - 1) } else { None }), Some(3));
    same!(x.ok_or("no"), Ok(4));
}
```

`std` adds `expect("why")`.

## Result

`Result<T, E>` is `Ok(x)` or `Err(e)`.

| Method                                | Result                                       |
| ------------------------------------- | -------------------------------------------- |
| `is_ok()`, `is_err()`                 | which one it is                              |
| `get()`, `or(x)`, `or_default()`      | as for `Option`                              |
| `or_else(f)`                          | the value, or what `f` returns for the error |
| `map(f)`, `map_err(f)`, `and_then(f)` | changes the value, the error, or both        |
| `value()`, `error()`                  | an `Option` of the one or the other          |
| `as_ref()`, `as_mut()`                | a `Result` of references                     |

```rust
#[test]
fn results() {
    let x: Result<u32, u32> = Err(3);

    same!(x.is_err(), true);
    same!(x.map_err(|e| e + 1), Err(4));
    same!(x.value(), None);
}
```

## Modules

| Module       | What is in it                                                           |
| ------------ | ----------------------------------------------------------------------- |
| `core::cmp`  | `min max`                                                               |
| `core::op`   | [the functions of `Iter`](iter.md)                                      |
| `core::mem`  | `take keep align_up swap replace`                                       |
| `core::ptr`  | `null null_mut drop_all`, for [unsafe code](../tour/unsafe.md)          |
| `core::utf8` | `check decode encode`: [bytes and texts](text.md#bytes-that-are-a-text) |

## Where the casks come from

See [your own core](owncore.md#where-the-casks-are).

Next: [Texts](text.md).
