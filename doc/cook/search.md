# Search without a panic

A binary search looks for a number in a sorted slice by halving the range. This one is marked
[`#[no_panic]`](../tour/proofs.md): the compiler proves that no index leaves the slice and nothing
overflows.

## The idea

`low` and `high` are the ends of the part that may still hold the number. Each turn looks at the
middle, and drops one half.

```rust
#[no_panic]
fn find(a: &[u32], x: u32) -> Option<usize> {
    let mut low = 0usize;
    let mut high = a.len();

    while low < high && high <= a.len() {
        let middle = low + (high - low) / 2;

        if a[middle] == x {
            return Some(middle);
        }

        if a[middle] < x {
            low = middle + 1;
        } else {
            high = middle;
        }
    }

    None
}

#[test]
fn finds() {
    let a = [1u32, 3, 5, 7, 9];

    same!(find(&a, 7), Some(3));
    same!(find(&a, 4), None);
}
```

## Why it is proven

- `middle` is written as `low + (high - low) / 2` and not `(low + high) / 2`, which could overflow.
- From `low < high`, `high - low` cannot go below zero, and `middle` is below `high`.
- `high <= a.len()` is always true, but it stands in the condition because after the first turn the
  compiler knows nothing else about `high`. With both facts, `middle < a.len()`, so the index is in
  range.
- `middle + 1` cannot overflow, since `middle < a.len()`.

The standard casks have this as `a.search(&x)`; see [Slices](../cask/slices.md).
