# Arenas

On this page: many values that are made one by one and end together.

An `Arena` hands out memory by moving an address forward, and gives all of it back at once. It is
the cheapest way to make many small values, and they can point to one another.

```rust
use alloc::Arena;

struct Node {
    value: u32,
    next: Option<&Node>,
}

#[test]
fn chain() {
    let all = Arena::new();
    let mut first: Option<&Node> = None;

    for value in 0..100 {
        first = Some(all.put(Node { value, next: first }));
    }

    let mut sum = 0;

    while let Some(n) = first {
        sum += n.value;
        first = n.next;
    }

    same!(sum, 4950);
}
```

`put(x)` stores a value and returns a `&mut` to it, which borrows the arena. So the arena lives as
long as any of them.

## Other functions

| Function   | What it does                      |
| ---------- | --------------------------------- |
| `put(x)`   | stores a value                    |
| `copy(&a)` | stores a copy of a slice          |
| `text(s)`  | stores a text                     |
| `reset()`  | begins again with the same memory |

```rust
use alloc::Arena;

#[test]
fn copied() {
    let all = Arena::new();
    let part = all.copy(&[1, 2, 3]);
    let name = all.text("Ada");

    assert!(part.len() == 3 && name == "Ada");
}
```

`reset` is an error while something from the arena is still used. The values are **not dropped**, so
do not put a `Str` or `Vec` into an arena.

`Arena::with(&a)` takes its memory from the allocator `a`. The compiler does not follow that, so it
needs `#[unsafe(mem)]`: `a` has to live as long as the arena.

Next: [Your own core](owncore.md).
