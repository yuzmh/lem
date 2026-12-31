# Box, Rc and Arc

One value on the heap: owned by one, shared in one thread, or shared between threads. They are in
`alloc`.

```rust
use alloc::{Box, Rc};

#[test]
fn owned() {
    let a = Box::new(5u32);
    let b = Rc::new(6u32);

    same!(*a + *b, 11);
}
```

| Type     | Owners                | Change it           |
| -------- | --------------------- | ------------------- |
| `Box<T>` | one                   | always              |
| `Rc<T>`  | many, one thread      | only with one owner |
| `Arc<T>` | many, several threads | only with one owner |

## Box

A type can contain itself only behind a pointer such as this, since it would have no end of size.

```rust
use alloc::Box;

enum Tree {
    Leaf(u32),
    Node(Box<Tree>, Box<Tree>),
}

impl Tree {
    fn sum(&self) -> u32 {
        match self {
            Leaf(n) => *n,
            Node(a, b) => a.sum() + b.sum(),
        }
    }
}

#[test]
fn trees() {
    let t = Tree::Node(Box::new(Tree::Leaf(1)), Box::new(Tree::Leaf(2)));

    same!(t.sum(), 3);
}
```

| Function       | What it does                                      |
| -------------- | ------------------------------------------------- |
| `Box::new(x)`  | moves `x` to the heap                             |
| `*b`, `b.f`    | the value; a box stands for it                    |
| `b.into()`     | takes the value out                               |
| `b.leak()`     | the address, which no longer ends the value       |
| `Box::own(at)` | a box of an address again; needs `#[unsafe(mem)]` |

`Box<dyn Trait>` is on the page of [objects](../tour/objects.md).

## Rc

`clone()` makes another owner, and the value ends with the last one. Nobody can change it while
there are others.

| Function     | What it does                                    |
| ------------ | ----------------------------------------------- |
| `Rc::new(x)` | the first owner                                 |
| `clone()`    | one more                                        |
| `owners()`   | how many there are                              |
| `same(&b)`   | whether both own one value, not only equal ones |
| `get_mut()`  | `&mut` if it has no other owner and no `Weak`   |
| `weak()`     | a `Weak` to it                                  |

```rust
use alloc::Rc;

#[test]
fn shared() {
    let mut a = Rc::new(5u32);
    let b = a.clone();

    assert!(*b == 5 && a.owners() == 2 && a.same(&b));
    assert!(a.get_mut().none());
}
```

## Weak

Two values that own each other in a circle never end. A `Weak` refers to a value without owning it,
such as from a child to its parent.

| Function      | What it does                                  |
| ------------- | --------------------------------------------- |
| `rc.weak()`   | a `Weak` to the value of an `Rc`              |
| `Weak::new()` | one that refers to nothing                    |
| `get()`       | an `Rc` of it, or `None` if the value is gone |
| `clone()`     | another one                                   |

```rust
use alloc::{Rc, Weak};

struct Node {
    name: u32,
    parent: Weak<Node>,
}

#[test]
fn up() {
    let top = Rc::new(Node { name: 1, parent: Weak::new() });
    let child = Rc::new(Node { name: 2, parent: top.weak() });

    same!(child.parent.get().map(|p| p.name), Some(1));
    same!(child.name, 2);
}
```

For a graph with many links, an [arena](arena.md) is often simpler.

## Arc

An `Arc` is an `Rc` for threads: its counts are atomic, and it has the trait
[`Send`](../tour/atomics.md#threads). Threads that only live as long as a call of
[`both` or `each`](thread.md) can borrow instead, which costs nothing.

| Function      | What it does                    |
| ------------- | ------------------------------- |
| `Arc::new(x)` | the first owner                 |
| `clone()`     | one more                        |
| `owners()`    | how many there are              |
| `same(&b)`    | whether both own one value      |
| `get_mut()`   | `&mut` if it has no other owner |

```rust
use alloc::Arc;
use std::thread;

#[test]
fn across_threads() {
    let all = Arc::new([1u32, 2, 3]);
    let (a, b) = thread::both(
        || {
            let mine = all.clone();

            mine[0] + mine[1]
        },
        || all[2],
    );

    same!(a + b, 6);
}
```

To change a value that several threads share, put a [`Lock`](sync.md#lock) in the `Arc`. A value
that is not safe to share, such as an `Rc`, makes the `Arc` one that threads cannot have.

## Costs

An `Rc` is one allocation with two counts in front of the value; an `Arc` one with one atomic
count. `clone` adds 1, so it does not copy the value.

Next: [Arenas and allocators](arena.md).
