# Random numbers

Numbers for games and tests, and bytes that nobody can guess. They are in `std::rand`.

```rust
use std::rand::Rand;

fn main() {
    let mut rand = Rand::new();

    println!("a die shows {}", rand.range(1, 7));
}
```

## Rand

`Rand::new()` begins somewhere else each time, and `Rand::from(seed)` gives the same numbers again.
It is xoshiro256++: fast, and guessable.

| Function        | Result                                                   |
| --------------- | -------------------------------------------------------- |
| `next()`        | any `u64`                                                |
| `below(n)`      | a number from 0 to below `n`                             |
| `range(a, b)`   | a number from `a` to below `b`, of any integer type      |
| `float()`       | a number from 0 to below 1                               |
| `chance(p)`     | `true` with probability `p`                              |
| `normal(m, sd)` | a number around `m` with standard deviation `sd`         |
| `weighted(&w)`  | an index, as often as its weight, or `None` if all are 0 |
| `pick(&all)`    | one of the values, or `None` if there is none            |
| `shuffle(all)`  | puts a slice into any order                              |

All numbers of a range have the same chance. `below(0)` and an empty range end the program.

```rust
use std::rand::Rand;

#[test]
fn drawing() {
    let mut rand = Rand::from(7);
    let mut cards = [1, 2, 3, 4, 5];

    rand.shuffle(&mut cards);
    assert!(rand.pick(&cards).is_some());
    assert!(!rand.chance(0.0) && rand.chance(1.0));
    same!(rand.weighted(&[0.0, 1.0]), Some(1));
}
```

## Secrets

For a key or a password, `rand::secret(&mut bytes)` fills an array from the generator of the
system. It fails only if the system cannot give any.

```rust
use std::rand;

#[test]
fn a_key() {
    let mut key = [0u8; 32];

    assert!(rand::secret(&mut key).is_ok());
}
```

## Common mistakes

- Using `Rand` for a secret: its numbers can be guessed from a few of them.
- Making a `Rand` in a loop: keep one.

Next: [The terminal](term.md).
