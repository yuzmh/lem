# Iterators

On this page: functions for everything that gives one value after another.

A range, a generator and any type with [`Iter`](../tour/iter.md#your-own-loop-values) have the
functions of the trait. A list gives references to its elements with `iter()`:

```rust
#[test]
fn chained() {
    let a = [1u32, 2, 3, 4];
    let odd = a.iter().filter(|x| **x % 2 == 1);

    same!(odd.map(|x| *x * 10).sum(), 40);
}
```

`Option<T>.iter()` gives a reference to the value once for `Some` and nothing for `None`.
A range can run backwards without allocating. With `std`, a finite generator also has `rev()`.
It collects all remaining values into a vector on the first call of `next()`.

```rust
#[test]
fn backwards() {
    let a = [1, 2, 3];
    let b = Some(7);

    same!(*a.iter().rev().next().get(), 3);
    same!((1..4).rev().next(), Some(3));
    same!(b.iter().count(), 1);
}
```

These give a new generator. They compute nothing until someone asks, and take no memory:

| Function       | The values it gives                                   |
| -------------- | ----------------------------------------------------- |
| `map(f)`       | `f(x)`                                                |
| `filter(f)`    | those for which `f(&x)` is true                       |
| `until(f)`     | those before the first one for which `f(&x)` is true  |
| `take(n)`      | the first `n`                                         |
| `skip(n)`      | all but the first `n`                                 |
| `index()`      | `(0, x0)`, `(1, x1)` and so on                        |
| `zip(other)`   | the values of both in pairs, as long as both have one |
| `chain(other)` | those of the first, and then those of the other       |

These go through the values and give a result:

| Function           | Result                                  |
| ------------------ | --------------------------------------- |
| `fold(first, f)`   | `f(f(first, x0), x1)` and so on         |
| `sum()`, `count()` | the sum, and how many there are         |
| `any(f)`, `all(f)` | whether `f` is true for one, or for all |
| `find(f)`          | the first value that `f` is true for    |
| `pos(f)`           | the number of that value, from 0 on     |

`any`, `all`, `find` and `pos` stop as soon as the result is known.

A generator is not a list: to keep all values, make a [`Vec`](vec.md) with `Vec::from`.

```rust
use alloc::Vec;

#[test]
fn kept() {
    let squares = Vec::from((0..4).map(|x| x * x));

    assert!(*squares == [0, 1, 4, 9]);
}
```

Next: [std](std.md).
