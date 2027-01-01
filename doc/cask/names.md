# Names, ids and short lists

Small things that make large programs fast: texts as numbers, values found by a number, and lists
that need no memory while they are short. They are in `alloc`.

## Intern

An `Intern` keeps each text once, and gives it a `Name`: a number of 4 bytes. To compare two names
compares two numbers.

```rust
use alloc::Intern;

#[test]
fn same_names() {
    let mut names = Intern::new();
    let a = names.put("width");
    let b = names.put("height");

    assert!(a != b && names.put("width") == a);
    same!(names.text(b), "height");
    same!(a.id(), 0);
}
```

| Function                  | What it does                                                  |
| ------------------------- | ------------------------------------------------------------- |
| `new()`, `with(n, bytes)` | an empty one, with room for `n` texts of so many bytes in all |
| `put(text)`               | the name of a text, a new one if the text is new              |
| `get(text)`               | its name, or `None`                                           |
| `text(name)`              | the text of a name                                            |
| `len()`, `empty()`        | how many there are                                            |
| `iter()`                  | each name with its text, from the first one on                |
| `clear()`                 | forgets all                                                   |

Names count from 0, so a `Vec` can hold something for each of them: `list[name.id()]`. All texts
together can have 4 GB. Use a name only with the `Intern` that gave it.

## Pool

A `Pool<T>` is a list of values that are found by an `Id<T>` of 4 bytes. Ids borrow nothing, so
values can point to each other.

```rust
use alloc::{Id, Pool};

struct Node {
    value: u32,
    next: Option<Id<Node>>,
}

#[test]
fn a_ring() {
    let mut all = Pool::<Node>::new();
    let a = all.put(Node { value: 1, next: None });
    let b = all.put(Node { value: 2, next: Some(a) });

    all.at_mut(a).next = Some(b);

    if let Some(x) = all.at(a).next {
        same!(all.at(x).value, 2);
    }
}
```

| Function                      | What it does                             |
| ----------------------------- | ---------------------------------------- |
| `new()`, `with(n)`            | an empty one, with room for `n`          |
| `put(x)`                      | puts `x` behind the others, gives its id |
| `at(id)`, `at_mut(id)`        | the value, to read or to change          |
| `all()`                       | all values, as a slice                   |
| `iter()`                      | each id with its value                   |
| `len()`, `empty()`, `clear()` | how many; ends all                       |

An `Option` of a `Name` or of an `Id` has 4 bytes, too. An id of another pool is not noticed: it
finds another value, or ends the program.

## Small

A `Small<T, N>` is a list whose first `N` values are in it. It takes memory from the heap only for
more. The values have to be `Copy`.

```rust
use alloc::Small;

#[test]
fn few() {
    let mut few = Small::<u32, 4>::new();

    few.extend(&[3, 1, 2]);
    few.sort();
    same!(few[..], [1u32, 2, 3]);
    assert!(!few.grown());
}
```

It has `push`, `pop`, `extend`, `trunc`, `clear`, and all that [slices](slices.md) can do.

## Table

`Map`, `Dict` and `Intern` are made of a `Table<T>`: places that a hash leads to. Use it for a table
whose keys are not in it, such as numbers of entries in a list.

| Function               | What it does                                                       |
| ---------------------- | ------------------------------------------------------------------ |
| `find(hash, same)`     | the slot of the value that `same` says yes to                      |
| `add(hash, x, hashof)` | puts a value that is not there, gives its slot                     |
| `at(slot)`             | a pointer to the value                                             |
| `take(slot)`           | takes it out; needs `#[unsafe(mem)]`, as the slot has to be in use |
| `taken()`              | the slots that are in use                                          |
| `reserve(n, hashof)`   | room for `n` more                                                  |

`hashof` gives the hash of a value, for when all have to move.

Next: [Queues](deque.md).
