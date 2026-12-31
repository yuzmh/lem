# Vec

On this page: a list that grows.

`alloc` is used by naming it: `use alloc::{vec, Vec};`. `Vec<T>` is a list on the heap that gives
its memory back when it ends. If there is no memory left, the program ends.

## Making and adding

`vec!(a, b)` makes one with these values, `Vec::<T>::new()` an empty one.

```rust
use alloc::{vec, Vec};

#[test]
fn made() {
    let mut v = vec!(3u32, 1, 2);
    let mut empty = Vec::<u8>::new();

    v.push(4);
    v.extend(&[5, 6]);
    empty.push(1);

    assert!(*v == [3, 1, 2, 4, 5, 6] && empty.len() == 1);
}
```

`*v` is the slice in the list. Since a `Vec` stands for its slice, `v.len()`, `v[0]`, `v.sort()` and
everything on the page of [slices](slices.md) work.

## Removing

```rust
use alloc::vec;

#[test]
fn removed() {
    let mut v = vec!(10, 20, 30, 40);

    same!(v.pop(), Some(40));
    same!(v.remove(0), 10);
    assert!(*v == [20, 30]);

    v.keep(|x| *x > 25);
    assert!(*v == [30]);
}
```

`remove(i)` keeps the order. `take(i)` moves the last element into the hole, which is faster.

## All functions

| Task       | Functions                                                             |
| ---------- | --------------------------------------------------------------------- |
| makes one  | `Vec::<T>::new()`, `with(n)`, `of([a, b])`, `repeat(x, n)`, `from(g)` |
| adds       | `push insert extend`                                                  |
| removes    | `pop remove take trunc clear keep dedup`                              |
| gives away | `each()`, a generator of the elements                                 |
| memory     | `cap reserve shrink`                                                  |

`with(n)` makes room for `n` elements, so that it does not grow again and again.

## Going through

`for x in &v` reads the elements, `for x in &mut v` changes them, and `v.each()` takes them out.

```rust
use alloc::vec;

#[test]
fn looped() {
    let mut v = vec!(1u32, 2, 3);

    for x in &mut v {
        *x *= 10;
    }

    let mut sum = 0;

    for x in v.each() {
        sum += x;
    }

    assert!(sum == 60);
}
```

`for x in v` on the list itself is an error.

A list of references is fine; it borrows what it holds, see
[stored references](../tour/returns.md#references-that-a-function-stores).

Next: [Str](str.md).
