# Queues

`Deque` adds and takes at both ends; `Priority` gives the largest value first. They are in `alloc`.

```rust
use alloc::Deque;

#[test]
fn queue() {
    let mut q = Deque::<u32>::new();

    q.push(2);
    q.push_front(1);
    same!(q.pop_front(), Some(1));
}
```

## Deque

`q[i]` is the value `i` places behind the front. All operations at the ends cost about one step.

| Function                      | What it does                                 |
| ----------------------------- | -------------------------------------------- |
| `new()`, `with(n)`, `from(g)` | makes one                                    |
| `push(x)`, `push_front(x)`    | adds at the back, or the front               |
| `pop()`, `pop_front()`        | takes from the back, or the front, or `None` |
| `insert(i, x)`, `remove(i)`   | in the middle; the shorter side moves        |
| `first()`, `last()`           | the ends                                     |
| `get(i)`, `get_mut(i)`        | at an index, or `None`                       |
| `flat()`                      | moves all into one slice, and returns it     |
| `iter()`, `iter_mut()`        | from the front                               |
| `len()`, `empty()`, `clear()` | how many; removes all                        |
| `reserve(n)`                  | makes room for `n` more                      |

```rust
use alloc::Deque;

fn main() {
    let mut q = Deque::from(0..5u32);

    q.insert(2, 100);

    let gone = q.remove(0);

    println!("{q} {gone}");
    q.flat().sort();
    println!("{q}");
}
```

```text
[1, 100, 2, 3, 4] 0
[1, 2, 3, 4, 100]
```

A `Deque` is faster than a `Vec` to take from the front, which a `Vec` does by moving everything.

## Priority

A `Priority<T>` is a heap: `pop` gives the largest value first, or the smallest with `lowest()`.
`push` and `pop` cost the log of the size, and `peek` one step.

| Function                      | What it does                     |
| ----------------------------- | -------------------------------- |
| `new()`, `lowest()`           | largest first, or smallest first |
| `push(x)`                     | adds                             |
| `peek()`, `pop()`             | the first one, stays or is taken |
| `len()`, `empty()`, `clear()` | how many; removes all            |
| `reserve(n)`                  | makes room for `n` more          |

```rust
use alloc::Priority;

fn main() {
    let mut jobs = Priority::lowest();

    for t in &[30u32, 10, 20] {
        jobs.push(*t);
    }

    while let Some(t) = jobs.pop() {
        println!("{t}");
    }
}
```

```text
10
20
30
```

Values need [`Order`](../tour/operators.md). To order by part of a value, put it in front in a
tuple: `(when, what)`. Values that are equal come out in any order.

Next: [Box, Rc and Arc](heap.md).
