# Map, Set and Deque

On this page: tables with keys, sets, and queues.

## Map

A `Map<K, V>` is a hash table: it finds a value by a key.

```rust
use alloc::{Map, Str};

#[test]
fn ages() {
    let mut ages = Map::<Str, u32>::new();

    ages.put(Str::from("ada"), 36);
    *ages.or_put(Str::from("alan"), 40) += 1;

    same!(ages.get("ada"), Some(&36));
    same!(ages.remove("alan"), Some(41));
    assert!(ages.len() == 1 && !ages.has("alan"));
}
```

`put` sets a value. `or_put` puts one only if the key is missing, and gives a reference to the value
either way. `get`, `has` and `remove` take a reference to the key, or to what it stands for: a
`str` for a `Str`. A number needs its type written, as `get(&3u32)`.

| Task          | Functions                                |
| ------------- | ---------------------------------------- |
| makes one     | `new`, `with(n)`                         |
| adds, changes | `put or_put get_mut reserve`             |
| asks          | `get has len empty`                      |
| removes       | `remove clear`                           |
| goes through  | `iter keys values`, which are generators |

The keys need [`Hash` and `Equal`](../tour/derives.md). The order of a map is not the order in
which the keys came.

## Set

A `Set<T>` holds each value once.

```rust
use alloc::Set;

#[test]
fn seen() {
    let mut seen = Set::<u32>::new();

    assert!(seen.add(3) && !seen.add(3));
    assert!(seen.has(&3u32) && seen.len() == 1);
}
```

`add` says whether the value was new. It has `new with from add has remove clear len empty reserve
iter`.

## Deque

A `Deque` is a queue that adds and takes at both ends. `q[i]` is the value `i` places behind the
front.

```rust
use alloc::Deque;

#[test]
fn queue() {
    let mut q = Deque::<u32>::new();

    q.push(2);
    q.push_front(1);
    q.push(3);

    assert!(q.len() == 3 && q[0] == 1);
    same!(q.pop_front(), Some(1));
    same!(q.pop(), Some(3));
}
```

It also has `new with first last get get_mut iter clear reserve len empty`.

Next: [Box, Rc and allocators](heap.md).
