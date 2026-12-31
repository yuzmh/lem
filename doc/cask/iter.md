# Iterators

On this page: functions that work on everything `for` can go through.

`core::iter` works on ranges, slices, generators and any type with
[`Iter`](../tour/iter.md#your-own-loop-values).

| Function                 | Result                                          |
| ------------------------ | ----------------------------------------------- |
| `map(a, f)`              | a generator of `f(x)`                           |
| `filter(a, f)`           | a generator of the values for which `f` is true |
| `fold(a, first, f)`      | `f(f(first, x0), x1)` and so on                 |
| `sum(a)`                 | the sum                                         |
| `count(a)`               | how many                                        |
| `any(a, f)`, `all(a, f)` | whether `f` is true for one, or for all         |

```rust
use core::iter;

#[test]
fn chained() {
    let a = [1u32, 2, 3, 4];
    let odd = iter::filter(&a, |x| **x % 2 == 1);
    let big = iter::map(odd, |x| *x * 10);

    same!(iter::sum(big), 40);
}
```

`map` and `filter` compute nothing until someone asks, and take no memory. A slice gives references,
so `x` here is a `&u32`, and `filter` gets a reference to it, a `&&u32`.

A generator is not a list: to keep all values, make a [`Vec`](vec.md) with `Vec::from`.

```rust
use alloc::Vec;
use core::iter;

#[test]
fn kept() {
    let squares = Vec::from(iter::map(0..4, |x| x * x));

    assert!(*squares == [0, 1, 4, 9]);
}
```

Next: [std](std.md).
