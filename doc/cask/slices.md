# Slices

On this page: what arrays, slices and [`Vec`](vec.md)s can do.

A function for a slice works on arrays and lists too, as both become a slice when one is wanted.

## Getting elements

`first last get(i) get_mut(i) min max` return an `Option`, since there may be nothing.

```rust
#[test]
fn elements() {
    let a = [3, 9, 1];

    same!(a.first(), Some(&3));
    same!(a.get(5), None);
    same!(a.max(), Some(&9));
}
```

`iter_mut()` goes through the elements to change them:

```rust
#[test]
fn changing() {
    let mut a = [1, 2, 3];

    for x in a.iter_mut() {
        *x *= 2;
    }

    assert!(a == [2, 4, 6]);
}
```

## Searching

| Function                    | Result                                             |
| --------------------------- | -------------------------------------------------- |
| `has(x)`, `find(x)`         | whether, and where, the first `x` is               |
| `pos(f)`, `rpos(f)`         | where the first, or last, element with `f` is      |
| `count(f)`                  | how many elements have `f`                         |
| `starts(a)`, `ends(a)`      | the ends                                           |
| `search(x)`, `search_by(f)` | in a sorted slice: `Ok(i)` if found, else `Err(i)` |

```rust
#[test]
fn searching() {
    let a = [1, 2, 3, 9];

    assert!(a.has(&2) && a.starts(&[1, 2]));
    same!(a.pos(|x| *x > 1), Some(1));
    same!(a.rpos(|x| *x < 3), Some(1));
    same!(a.count(|x| *x > 1), 3);
    same!(a.search(&3), Ok(2));
    same!(a.search(&5), Err(3));
}
```

`Err(3)` is where `5` would go.

## Sorting

`sort()` orders by `Order`, `sort_by(f)` by a test for "comes before", and `sorted()` tells whether
it is in order.

```rust
#[test]
fn sorting() {
    let mut a = [3u32, 9, 1, 2];

    a.sort();
    assert!(a == [1, 2, 3, 9] && a.sorted());

    a.sort_by(|x, y| *x > *y);
    assert!(a == [9, 3, 2, 1]);
}
```

Sorting takes no memory, and equal elements may change places.

## Changing

`fill(x)` sets all, `set(a)` copies from a slice of the same length, `swap(i, j)` and `rev()` move
elements.

```rust
#[test]
fn changing() {
    let mut a = [1, 2, 3];

    a.rev();
    a.swap(0, 1);
    assert!(a == [2, 3, 1]);

    a.fill(0);
    a.set(&[4, 5, 6]);
    assert!(a == [4, 5, 6]);
}
```

## Parts

`split(i)` gives two parts that can change at once. `chunks(n)` gives parts of `n` elements, the
last one shorter, and `windows(n)` every run of `n` elements.

```rust
#[test]
fn chunked() {
    let a = [1, 2, 3, 4, 5];
    let mut n = 0;

    for part in a.chunks(2) {
        n = n * 10 + part.len();
    }

    assert!(n == 221);
}
```

Next: [Iterators](iter.md).
