# Arrays and slices

On this page: several values of one type in a row, and a view of a part of them.

## Arrays

`[a, b, c]` is an array. Its type is `[T; N]`: `N` values of type `T`, side by side in memory. The
length is a part of the type and never changes.

```rust
#[test]
fn arrays() {
    let mut a = [10, 20, 30];

    a[0] = 11;

    assert!(a[0] == 11 && a[2] == 30 && a.len() == 3);
}
```

`a[i]` is element number `i`, counted from 0. Any number without a sign can be `i`, from `u8` to
`u32`, and `usize`.

## Repeated values

`[x; n]` is `n` copies of `x`. It is how large arrays begin.

```rust
#[test]
fn repeated() {
    let zeros = [0u8; 100];
    let grid = [[1; 3]; 2];

    assert!(zeros.len() == 100 && grid[1][2] == 1);
}
```

`n` has to be known while compiling, and `x` has to be a value that can be copied.

## Out of bounds

An index that is too large never reads other memory. If the compiler knows it, it is an error:

```melo
fn main() {
    let a = [1, 2, 3];

    println!("{}", a[5]); // error: this index is out of bounds
}
```

Else the program ends at that line. With `melo run` and `melo test`, the output shows the two
numbers:

```text
the index is 5, and the length 2
idx.me:2:6: this index is out of bounds
```

## Slices

A _slice_ is a view of elements that lie elsewhere: an address and a length. It is written
`&[T]`, and `&` means "a [reference](borrow.md)".

```rust
fn sum(all: &[u32]) -> u32 {
    let mut n = 0;

    for x in all {
        n += *x;
    }

    n
}

#[test]
fn sums() {
    let a = [1u32, 2, 3, 4];
    let b = [10u32, 20];

    assert!(sum(&a) == 10 && sum(&b) == 30);
}
```

`sum` takes arrays of any length. The `u32` behind the first number is there because a number in an
array does not take its type from a later use; without it, `a` would hold `i32`s. In `for x in all`,
`x` is a reference to an element, and `*x` is the element itself.

## Parts

`a[from..to]` is the part from `from` up to, but not including, `to`. Either end can be left out.

```rust
#[test]
fn parts() {
    let a = [1, 2, 3, 4];

    assert!(a[1..3].len() == 2);
    assert!(a[..2][1] == 2 && a[2..][0] == 3 && a[..].len() == 4);
}
```

Making a part copies nothing. `a[1..=2]` has the element 2 in it.

## Looping and changing

`for x in &a` reads the elements. `for x in &mut a` can change them.

```rust
#[test]
fn double() {
    let mut a = [1, 2, 3];

    for x in &mut a {
        *x *= 2;
    }

    assert!(a == [2, 4, 6]);
}
```

`for x in a` takes the elements themselves, and `a` is gone after it:

```rust
#[test]
fn taken() {
    let mut sum = 0;

    for (price, n) in [(3, 2), (10, 1)] {
        sum += price * n;
    }

    assert!(sum == 16);
}
```

For a list that grows, see [`Vec`](../cask/vec.md). For what slices can do, such as sorting and
searching, see [Slices](../cask/slices.md).

Next: [Texts and tuples](texts.md).
