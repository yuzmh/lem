# References

On this page: how to use a value without owning it, and the two rules that keep this safe.

## Borrowing

`&x` makes a _reference_: it points at `x` without owning it. This is called _borrowing_. The value
stays with its owner.

```rust
use alloc::Str;

fn length(s: &Str) -> usize {
    s.len()
}

#[test]
fn look() {
    let name = Str::from("Ada");

    assert!(length(&name) == 3);
    assert!(name.len() == 3);
}
```

`length` takes a `&Str`. After the call, `name` is still usable.

## Following a reference

`*r` is the value that `r` points to. Fields, methods and indices find it without the `*`.

```rust
#[test]
fn follow() {
    let n = 5;
    let r = &n;

    assert!(*r + 1 == 6);
}
```

## Changing through a reference

`&mut x` borrows a value so that it can be changed. `x` itself has to be `mut`.

```rust
fn grow(n: &mut u32) {
    *n += 1;
}

#[test]
fn growing() {
    let mut x = 1;

    grow(&mut x);
    grow(&mut x);

    assert!(x == 3);
}
```

## Many readers or one writer

A value can be borrowed by many `&` at once, or by one `&mut`, never both. While a `&mut` exists,
nobody else reads or writes the value. This rules out that data changes under your feet.

```rust
#[test]
fn readers() {
    let x = 7;
    let a = &x;
    let b = &x;

    assert!(*a + *b == 14);
}
```

Two writers are an error:

```melo
fn main() {
    let mut x = 1;
    let a = &mut x;
    let b = &mut x; // error: `x` cannot change, because it is borrowed with &mut

    *a += 1;
    *b += 1;
}
```

## Changing what is borrowed

While someone holds a reference, the owner cannot change the value. The classic case is a list that
grows: it may move to new memory, and an old reference would point at nothing.

```melo
use alloc::vec;

fn main() {
    let mut v = vec!(1u32, 2);
    let first = &v[0];

    v.push(3); // error: `v` cannot change, because it is borrowed
    println!("{first}");
}
```

The compiler also shows where `v` was borrowed, and that `first` is used later.

## Moving a reference

A `&mut` is the only way to its value, and goes along when something that holds it is moved. So
nothing can be borrowed through it then:

```melo
struct Holder { r: &mut u32 }

fn main() {
    let mut x = 1u32;
    let a = Holder { r: &mut x };
    let s = &mut *a.r;
    let b = a; // error: `a` cannot be moved, because it is borrowed with &mut

    *b.r = 2;
    *s = 3;
}
```

Without this error, `b.r` and `s` would both change `x`.

## A borrow ends at its last use

A reference is over after its last use, not at the end of its block. So this is fine:

```rust
use alloc::vec;

#[test]
fn ended() {
    let mut v = vec!(1u32, 2);
    let first = &v[0];

    assert!(*first == 1);

    v.push(3);
    assert!(v.len() == 3);
}
```

Moving `v.push(3)` above the first `assert!` would break it.

## A reference cannot outlive its value

The value has to live as long as the reference is used.

```melo
fn main() {
    let r;

    {
        let x = 5u32;

        r = &x;
    } // error: `x` cannot end here, because it is borrowed

    println!("{r}");
}
```

## Parts

Two fields of a struct can be borrowed at once, since they are apart. Two elements of an array
cannot, because indices are only known when the program runs. `split` gives two slices that do not
overlap.

```rust
#[test]
fn halves() {
    let mut a = [1, 2, 3];
    let (left, right) = a.split(1);

    left[0] += right[0];

    assert!(a == [3, 2, 3]);
}
```

Next: [What functions return](returns.md).
