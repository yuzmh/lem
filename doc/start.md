# Quick start

This page goes through the main parts of LEM with one small example each. It needs an
[installed](install.md) `lem`. Each block is a program of its own: put it into `src/main.em`, or
into a file, and run its tests with `lem test`.

## A program

```sh
lem new hello
cd hello
lem run
```

`lem new` makes this folder:

```text
hello/
  cask.lem         the name of the cask, and its settings
  src/main.em      the program
  test/all.em      tests
  bench/all.em     measurements
  .gitignore       leaves out what lem makes
```

`src/main.em` prints a text:

```rust
fn main() {
    println!("Hello from LEM");
}
```

- `fn main` is where the program begins.
- `println!` writes all its arguments, one behind the other: `println!("n = ", 5)`.
- `lem run` compiles and starts it. `lem build` makes `out/fast/hello`, which is optimized for
  speed.

More in [The command](tool/index.md) and [Casks](tool/cask.md).

## Tests

A function with `#[test]` is a test. `lem test` runs all of them:

```rust
fn area(w: u32, h: u32) -> u32 {
    w * h
}

#[test]
fn areas() {
    assert!(area(3, 4) == 12);
}

#[test(panic)]
fn too_large() {
    area(100_000, 100_000);
}
```

`w * h` stops the program if the result does not fit into a `u32`, in all builds. So the second test
expects a _panic_, which is such an end. More in [Tests](tool/tests.md).

## Values

```rust
struct Point {
    x: i32,
    y: i32,
}

enum Shape {
    Circle(f64),
    Rect { w: f64, h: f64 },
    Empty,
}

fn area(s: &Shape) -> f64 {
    match s {
        Circle(r) => 3.14 * *r * *r,
        Rect { w, h } => *w * *h,
        Empty => 0.0,
    }
}

#[test]
fn values() {
    let p = Point { x: 1, y: 2 };
    let mut sum = p.x + p.y;

    for i in 0..10 {
        sum += i;
    }

    assert!(sum == 48);
    assert!(area(&Shape::Rect { w: 2.0, h: 3.0 }) == 6.0);
}
```

A `match` covers all variants, or is an error. More in [Values and types](language/values.md),
[Structs and enums](language/structs.md) and [Patterns](language/patterns.md).

## Ownership

Each value has one owner, and ends with it. A reference borrows a value. The compiler finds out how
long it may live, so nobody writes lifetimes:

```rust
fn longer(a: &[u8], b: &[u8]) -> &[u8] {
    if a.len() > b.len() {
        a
    } else {
        b
    }
}

#[test]
fn borrowed() {
    let a = [1u8, 2, 3];

    assert!(longer(&a, &a[1..2]).len() == 3);
}
```

A reference that would outlive its value is an error. More in [Ownership](language/ownership.md).

## Conditions

Types and functions can say what has to hold. The compiler proves it, or checks it at run time:

```rust
type Percent = u8 where self <= 100;

#[pre(b != 0)]
fn div(a: u32, b: u32) -> u32 {
    a / b
}

#[no_panic]
fn part(all: u32, p: Percent) -> u32 {
    div(all, 100) *% (p as u32)
}

#[test]
fn conditions() {
    assert!(part(1000, 25) == 250);
}
```

`#[no_panic]` asks for a proof of all of them. Here, 100 is not 0, and `*%` cannot fail. More in
[Conditions](language/conditions.md).

## Any type

```rust
trait Area {
    fn area(&self) -> u32;
}

struct Square {
    side: u32,
}

impl Area for Square {
    fn area(&self) -> u32 {
        self.side * self.side
    }
}

fn both<A: Area, B: Area>(a: &A, b: &B) -> u32 {
    a.area() + b.area()
}

fn twice<T, F: fn(T) -> T>(x: T, f: F) -> T {
    f(f(x))
}

#[test]
fn generic() {
    let step = 5;

    assert!(both(&Square { side: 1 }, &Square { side: 2 }) == 5);
    assert!(twice(1, |x| x + step) == 11);
}
```

`|x| x + step` is a _closure_: a function that uses what is around it. More in [Generics and
traits](language/generics.md) and [Functions and closures](language/functions.md).

## Code that writes code

A macro is a function that runs in the compiler. It takes trees of the program and returns one:

```rust
macro square(x: Expr) -> Expr {
    quote { { let v = $x; v * v } }
}

#[derive(Copy, Equal)]
struct Point {
    x: i32,
    y: i32,
}

#[test]
fn made() {
    let p = Point { x: 1, y: 2 };

    assert!(square!(10 + 2) == 144);
    assert!(p == Point { x: 1, y: 2 });
}
```

`derive` calls macros as well, and you can write your own. More in [Macros and
derives](language/macros.md).

## Values one after another

A generator returns many values, and waits between them:

```rust
fn count(n: u32) -> gen<u32> {
    for i in 0..n {
        yield i;
    }
}

#[test]
fn sums() {
    let mut sum = 0;

    for x in count(4) {
        sum += x;
    }

    assert!(sum == 6);
}
```

It takes no memory from the heap. More in [Generators and tasks](language/generators.md).

## Memory from the heap

The cask `alloc` has lists, texts and more. A program has it as soon as it names it:

```rust
use alloc::{format, list};

#[test]
fn heap() {
    let mut v = list!(3u32, 1, 2);

    v.push(9);
    core::sort::sort(v.allmut());

    let text = format!(v[0], " to ", v[3]);

    assert!(text.text() == "1 to 9");
}
```

More in [Memory from the heap](language/alloc.md).

## C

`extern "C"` declares what comes from C. The compiler cannot look into it, so each call needs
`#[unsafe(ffi)]`:

```rust
extern "C" {
    fn getpid() -> i32;
}

#[test]
fn calls() {
    assert!(
        #[unsafe(ffi)]
        getpid()
            > 0
    );
}
```

More in [C and other languages](language/ffi.md).

## Look inside

```sh
lem check -c        # which checks are left for run time
lem build -t        # how long each step takes
lem build -b:asm    # the machine code
lem build -x aarch64-linux-gnu -r FOLDER    # for another computer
```

More in [Debugging](tool/debug.md) and [Performance](tool/performance.md).
