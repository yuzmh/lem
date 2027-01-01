# Maps and sets

Find values by a key: `Map` and `Set` are hash tables, `Dict` keeps the order in which keys came,
`Tree` sorts them, and `Bits` is a set of small numbers. They are in `alloc`.

```rust
use alloc::{Map, Str};

#[test]
fn ages() {
    let mut ages = Map::<Str, u32>::new();

    ages.put(Str::from("ada"), 36);
    same!(ages.get("ada"), Some(&36));
}
```

| Type         | Order of keys  | Keys need          | `get` costs     |
| ------------ | -------------- | ------------------ | --------------- |
| `Map<K, V>`  | none           | `Hash` and `Equal` | about 1 step    |
| `Set<T>`     | none           | `Hash` and `Equal` | about 1 step    |
| `Dict<K, V>` | as they came   | `Hash` and `Equal` | about 2 steps   |
| `Tree<K, V>` | from the small | `Order`            | log of the size |
| `Bits`       | from the small | `usize` numbers    | 1 step          |

Use a `Map` unless you need the order. A number needs its type written, as `get(&3u32)`.

## Map

| Function                             | What it does                                             |
| ------------------------------------ | -------------------------------------------------------- |
| `new()`, `with(n)`                   | an empty one, with room for `n`                          |
| `from(g)`                            | of pairs that a generator gives; the last key wins       |
| `put(k, v)`                          | sets, returns the old value                              |
| `or_put(k, v)`                       | puts `v` only if `k` is missing; gives `&mut` either way |
| `or_put_with(k, f)`                  | the same, `f()` makes the value only when needed         |
| `get(&k)`, `get_mut(&k)`             | the value, or `None`                                     |
| `has(&k)`                            | whether the key is there                                 |
| `remove(&k)`                         | takes the value out                                      |
| `keep(f)`                            | keeps the entries that `f(&k, &mut v)` is true for       |
| `len()`, `empty()`                   | how many                                                 |
| `clear()`                            | removes all                                              |
| `reserve(n)`, `shrink()`             | makes room for `n` more, or gives room back              |
| `iter()`, `iter_mut()`               | pairs, to read, or with `&mut V`                         |
| `keys()`, `values()`, `values_mut()` | only one side                                            |

`get`, `has` and `remove` take a reference to the key, or to what it stands for: a `str` for a
`Str`.

```rust
use alloc::Map;

fn main() {
    let mut count = Map::<u32, u32>::new();

    for x in &[3u32, 1, 3, 3] {
        *count.or_put(*x, 0) += 1;
    }

    println!("{}", count.get(&3u32));
    count.keep(|_, n| *n > 1);
    println!("{}", count.len());
}
```

```text
Some(3)
1
```

The order of a map is not the order in which the keys came, and it is not stable. A table of 16
slots at once is compared with vectors, where the processor [has them](../ref/when.md).

## Dict

A `Dict` is a map that goes through its entries in the order in which their keys came. Use it if
what the program writes depends on the order.

```rust
use alloc::Dict;

fn main() {
    let mut count = Dict::<&str, u32>::new();

    for word in "to be or not to be".split(" ") {
        *count.or_put(word, 0) += 1;
    }

    println!("{count}");
}
```

```text
{to: 2, be: 2, or: 1, not: 1}
```

It has the functions of a `Map` without `remove`, `keep` and `shrink`. `pop()` takes the last entry
out, `find(&k)` tells the place of a key, and `at(i)` gives the entry at a place.

## Set

| Function                             | What it does                                |
| ------------------------------------ | ------------------------------------------- |
| `new()`, `with(n)`, `from(g)`        | makes one                                   |
| `add(x)`                             | adds, and says whether it was new           |
| `has(&x)`, `remove(&x)`              | asks, or takes out                          |
| `len()`, `empty()`, `clear()`        | how many; removes all                       |
| `reserve(n)`, `iter()`               | makes room; gives the values                |
| `union(&b)`, `inter(&b)`, `diff(&b)` | generators of both, of common, of only here |
| `subset(&b)`                         | whether all of this is in `b`               |

```rust
use alloc::Set;

#[test]
fn seen() {
    let a = Set::from(0..6u32);
    let b = Set::from(4..8u32);

    same!(a.union(&b).count(), 8);
    same!(a.inter(&b).count(), 2);
    same!(a.diff(&b).count(), 4);
    assert!(!a.subset(&b));
}
```

## Tree

A `Tree<K, V>` is a map whose keys are kept in order, as a B-tree.

| Function                            | What it does                                 |
| ----------------------------------- | -------------------------------------------- |
| `new()`, `from(g)`                  | makes one                                    |
| `put(k, v)`, `remove(&k)`           | as for a `Map`                               |
| `get(&k)`, `get_mut(&k)`, `has(&k)` | as for a `Map`                               |
| `first()`, `last()`                 | the entry with the smallest, or largest, key |
| `iter()`, `keys()`, `values()`      | in the order of the keys                     |
| `since(&k)`                         | `iter` from the first key not before `k`     |
| `len()`, `empty()`, `clear()`       | how many; removes all                        |

```rust
use alloc::Tree;

fn main() {
    let mut scores: Tree<u32, u32> = Tree::new();

    for x in &[30u32, 10, 20] {
        scores.put(*x, *x * 2);
    }

    println!("{scores}");

    for (key, _) in scores.since(&15u32) {
        println!("{key}");
    }
}
```

```text
{10: 20, 20: 40, 30: 60}
20
30
```

Keys need [`Order`](../tour/operators.md). A `Tree` is slower than a `Map` to find one key, about 3
times for a few hundred, but much faster than a sorted `Vec` to insert into once there are more
than a few hundred.

## Bits

A `Bits` is a set of numbers, one bit for each number up to the largest.

| Function                      | What it does                           |
| ----------------------------- | -------------------------------------- |
| `new()`, `with(n)`            | empty, with room for numbers below `n` |
| `add(n)`, `remove(n)`         | true if it changed                     |
| `has(n)`                      | whether it is there                    |
| `len()`, `empty()`, `clear()` | how many; removes all                  |
| `below(n)`, `from(g)`         | all numbers below `n`, or those of `g` |
| `join(&b)`                    | adds all of `b`                        |
| `meet(&b)`, `cut(&b)`         | keeps, or takes out, those in `b`      |
| `meets(&b)`, `subset(&b)`     | whether one, or all, are in `b`        |
| `next(n)`                     | the first number from `n` on           |
| `iter()`                      | the numbers, from the smallest         |

`join`, `meet` and `cut` return whether the set changed, and take many numbers at once.

```rust
use alloc::Bits;

#[test]
fn primes() {
    let mut composite = Bits::with(100);

    for i in 2..10 {
        for k in 2..100 / i {
            composite.add(i * k);
        }
    }

    assert!(composite.has(9) && !composite.has(7));
}
```

## Common mistakes

- Using `Bits` for large sparse numbers: it takes a bit for each number below the largest.
- Changing the keys of a map through `keys()`: they cannot be changed.

Next: [Names, ids and short lists](names.md).
