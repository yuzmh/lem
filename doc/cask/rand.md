# Random numbers

On this page: numbers for games, and bytes that nobody can guess. They are in `std::rand`.

## Rand

`Rand::new()` begins somewhere else each time, and `Rand::from(seed)` gives the same numbers again.

| Function       | Result or effect                                    |
| -------------- | --------------------------------------------------- |
| `next()`       | any `u64`                                           |
| `below(n)`     | a number from 0 to below `n`                        |
| `range(a, b)`  | a number from `a` to below `b`, of any integer type |
| `float()`      | a number from 0 to below 1                          |
| `pick(&all)`   | one of the values, or `None` if there is none       |
| `shuffle(all)` | puts a slice into any order                         |

All numbers of a range have the same chance.

```rust
use std::rand::Rand;

#[test]
fn dice() {
    let mut rand = Rand::from(7);
    let n = rand.range(1, 7);

    assert!(n >= 1 && n <= 6);
    assert!(rand.range(-5, 5) < 5);
    assert!(rand.pick(&["heads", "tails"]).some());
}
```

## Secrets

The numbers of `Rand` can be guessed. For a key or a password, `rand::secret(&mut bytes)` fills an
array from the generator of the system.

```rust
use std::rand;

#[test]
fn a_key() {
    let mut key = [0u8; 32];

    assert!(rand::secret(&mut key).ok());
}
```

Next: [The terminal](term.md).
