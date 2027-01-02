# Vec

A list that grows, on the heap. It is in `alloc`.

```rust
use alloc::vec;

#[test]
fn grows() {
    let mut v = vec!(3, 1, 2);

    v.push(4);
    v.sort();
    assert!(*v == [1, 2, 3, 4]);
}
```

A `Vec<T>` gives its memory back when it ends. If there is no memory left, the program ends. It
stands for its slice, `*v`, so `len`, `v[i]`, `sort`, `iter`, `first`, `last` and everything else on
the page of [slices](slices.md) work on it.

## Making one

| Function            | What it makes                           |
| ------------------- | --------------------------------------- |
| `vec!(a, b)`        | a list of these values                  |
| `Vec::new()`        | an empty one, which needs no memory yet |
| `Vec::with(n)`      | an empty one with room for `n`          |
| `Vec::of([a, b])`   | the values of an array                  |
| `Vec::repeat(x, n)` | `n` copies of `x`                       |
| `Vec::from(g)`      | what a generator gives                  |

`with(n)` makes room once, so that pushing does not grow it again and again.

## Adding and removing

| Function                 | What it does                                              |
| ------------------------ | --------------------------------------------------------- |
| `push(x)`                | adds at the end                                           |
| `insert(i, x)`           | puts before index `i`; the rest moves                     |
| `extend(&s)`             | adds clones of a slice                                    |
| `push_all(g)`            | adds what a generator gives, such as `other.each()`       |
| `append(&mut other)`     | moves all of another one, which is empty after            |
| `resize(n, x)`           | makes it `n` long, with copies of `x`                     |
| `pop()`                  | takes the last, or `None`                                 |
| `remove(i)`              | takes index `i`; the rest moves                           |
| `take(i)`                | takes `i` and puts the last in its place, which is faster |
| `trunc(n)`, `clear()`    | drops the end, or all                                     |
| `keep(f)`                | keeps what `f` is true for                                |
| `dedup()`, `dedup_by(f)` | removes values equal to the one before                    |
| `drain(from, to)`        | takes a range out, and returns it                         |
| `replace_range(i, j, &s)` | copies over a range for `T: Copy`, discarding the old part |
| `splice(from, to, &s)`   | puts clones of `s` in place of a range, returns the old   |

An index outside the list ends the program.

```rust
use alloc::vec;

fn main() {
    let mut v = vec!(10, 20, 30, 40, 50);
    let part = v.drain(1, 3);

    println!("{v} {part}");

    let old = v.splice(0, 1, &[1, 2]);

    println!("{v} {old}");
}
```

```text
[10, 40, 50] [20, 30]
[1, 2, 40, 50] [10]
```

## Going through

`for x in &v` reads the elements, `for x in &mut v` changes them, and `v.each()` takes them out
with an `Each` generator:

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

    same!(sum, 60);
}
```

`for x in v` on the list itself is an error. A list of references is fine; it borrows what it holds,
see [stored references](../tour/returns.md#references-that-a-function-stores).

## Memory

| Function     | What it does                     |
| ------------ | -------------------------------- |
| `cap()`      | how many fit before it grows     |
| `reserve(n)` | makes room for `n` more          |
| `shrink()`   | gives back room that is not used |

It grows by doubling, so `n` pushes cost `n` work in all. `insert`, `remove`, `drain` and `splice`
move what comes behind.

## Common mistakes

- `v[i]` in a loop where `for x in &v` says the same without a check.
- Keeping `&v[0]` while pushing: the compiler refuses, since the list can move.

Next: [Str](str.md).
