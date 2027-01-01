# Functions

On this page: parameters, results, and functions that are inside of others.

## Parameters and results

`fn` declares a function. Each parameter has a type, and the type of the result stands behind `->`.

```rust
fn add(a: u32, b: u32) -> u32 {
    a + b
}

#[test]
fn adding() {
    assert!(add(2, 3) == 5);
}
```

The last expression without `;` is the result. Writing types at this border is what lets the
compiler check a call without looking inside the function.

A function may be declared after its use. The order of items does not matter.

## No result

Without `->`, a function returns nothing, which is written `()`.

```rust
fn check(n: u32) {
    assert!(n < 10);
}

#[test]
fn checks() {
    check(3);
}
```

## return

`return` leaves the function early.

```rust
fn half(n: u32) -> u32 {
    if n == 0 {
        return 0;
    }

    n / 2
}

#[test]
fn halves() {
    assert!(half(0) == 0 && half(9) == 4);
}
```

A function with a result has to give one on every way. Else the compiler says which type it
expected and finds `()`.

## Parameters that change

A parameter cannot change unless it is `mut`. The change stays inside the function.

```rust
fn shrink(mut n: u32) -> u32 {
    n /= 2;
    n
}

#[test]
fn copies() {
    let big = 8;

    assert!(shrink(big) == 4 && big == 8);
}
```

`shrink` gets a copy of the number. To change the caller's variable, pass
[a reference](borrow.md).

## Functions inside of functions

A block can declare items of its own: functions, constants, types. They are visible in that block
only, and do not see its variables.

```rust
fn area(w: u32, h: u32) -> u32 {
    fn limit(x: u32) -> u32 {
        if x < 100 { x } else { 100 }
    }

    limit(w) * limit(h)
}

#[test]
fn inner() {
    assert!(area(2, 1000) == 200);
}
```

Use a [closure](closures.md) when the inner function needs a variable.

## Functions that never return

The type `never` is for a function that does not come back, for example one that always panics.

```rust
fn fail() -> never {
    panic!("cannot go on");
}

#[test(panic)]
fn stops() {
    fail();
}
```

`panic!` ends the program and says where. `panic!` and `assert!` take
a text as `println!` does: `assert!(n < 9, "{n} is too large")`.

Next: [Arrays and slices](arrays.md).
