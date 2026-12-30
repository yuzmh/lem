# The language

LEM looks like Rust, and this page mostly says what is different. The examples run as tests.

## Values and types

`bool`, `u8` to `u128`, `i8` to `i128`, `usize`, `isize`, `f32` and `f64` are always there. `f16`,
`f80` and `f128` need `#![enable(f16, f80, f128)]`. Native types have lowercase names, and all
others are written like `Point`. There also are `[T; N]`, `[T]`, `str`, `(T, U)`, `range<T>`,
`never`, references `&T` and `&mut T`, and pointers `*const T` and `*mut T`.

Numbers only change their type with `as`. A literal takes the type that its first use asks for, and
is an `i32` or `f64` otherwise, as it is when it becomes a part of an array or a tuple. `+`, `-`,
`*`, `/` and `<<` stop the program when the result does not fit, in all builds. `+%`, `-%` and `*%`
wrap.

```rust
struct Point { x: i32, y: i32 }

enum Shape { Circle(f64), Rect { w: f64, h: f64 }, Empty }

impl Shape {
    fn area(&self) -> f64 {
        match self {
            Circle(r) => 3.14 * *r * *r,
            Rect { w, h } => *w * *h,
            Empty => 0.0,
        }
    }
}

#[test]
fn values() {
    let p = Point { x: 1, y: 2 };
    let (a, b) = (p.x as u8, 255u8);

    assert!(b +% a == 0);
    assert!(Shape::Rect { w: 2.0, h: 3.0 }.area() == 6.0);

    let mut sum = 0;

    for i in 0..10 { sum += i; }

    assert!(sum == 45);
}
```

In a pattern, the variants of the type need no `Shape::`. A `match` covers all values, or is an
error.

## Ownership

A value has one owner and is dropped at the end of the owner's block, by `impl Drop` if it has one.
`#[derive(Copy)]` makes a type that is copied. A reference may live as long as it is not used after
its value has changed, moved or ended. For functions, the compiler finds out which parameters the
result can point into, so nobody writes lifetimes:

```rust
fn longer(a: &[u8], b: &[u8]) -> &[u8] {
    if a.len() > b.len() { a } else { b }
}

#[test]
fn borrowed() {
    let a = [1u8, 2, 3];

    assert!(longer(&a, &a[1..2]).len() == 3);
}
```

So a change in the body of a function can break its callers. A value that borrows cannot be stored
behind a reference.

## Values and types in `<>`

Types and constants are parameters alike. An `impl` has the parameters of its type:

```rust
type Below<N: usize> = usize where self < N;

struct Grid<T, W: usize, H: usize> { cells: [[T; W]; H] }

impl Grid<T, W, H> {
    #[no_panic]
    fn at(&self, x: Below<W>, y: Below<H>) -> &T { &self.cells[y][x] }
}

trait Area {
    fn area(&self) -> u32;
    fn twice(&self) -> u32 { self.area() * 2 }
}

impl Area for u32 { fn area(&self) -> u32 { *self } }

fn both<A: Area, B: Area>(a: &A, b: &B) -> u32 { a.area() + b.twice() }

#[test]
fn generic() {
    let g = Grid::<u8, 3, 2> { cells: [[1, 2, 3], [4, 5, 6]] };

    assert!(*g.at(2, 1) == 6);
    assert!(both(&1u32, &2u32) == 5);
}
```

A generic function is checked for each set of types that it is used with, so one that nobody uses is
only parsed.

## Conditions

`type T = U where ...`, `#[pre(...)]`, `#[post(...)]`, `#[inv(...)]` and `assert!` all go through
the same steps, together with overflows, divisions and indices:

1. A condition that is proven costs nothing.
2. One that can never hold is an error, except for `assert!`.
3. All others are checked at run time. In a function with `#[no_panic]` they are errors.

The caller has to keep `pre`, and may rely on `post`. A struct keeps `inv` after each assignment to
a field that it reads, and such a field cannot be borrowed with `&mut`.

```rust
#[inv(self.low <= self.high)]
struct Span { low: u32, high: u32 }

#[no_panic]
fn size(s: &Span) -> u32 { s.high - s.low }

#[test]
fn spans() {
    assert!(size(&Span { low: 2, high: 5 }) == 3);
}
```

## Attributes

`#[...]` is for what follows, and `#![...]` for what is around it.

| Attribute                              | What it means                                              |
| -------------------------------------- | ---------------------------------------------------------- |
| `pre`, `post`, `inv`                   | conditions, checked or proven                              |
| `pure`, `no_alloc`, `no_panic`         | promises, which the compiler verifies through all calls    |
| `unsafe(mem)`, `unsafe(ffi)`, `unsafe(asm)` | on a function, callers need the same; elsewhere, allows it |
| `inline`, `cold`                       | hints                                                      |
| `export`                               | keeps the name for other languages                         |
| `enable`, `disable`, `forbid`          | features, in this scope                                    |
| `test`, `test(panic)`                  | a test, or one that has to stop the program                |
| `derive(Copy)`                         | values are copied                                          |
| `try`                                  | an enum of two variants whose second one `?` returns       |

An attribute on an `extern` function, such as `no_alloc`, is trusted. An unknown one is an error.

The features are `f16 f80 f128 float range macro generic mem ffi asm simd atomic`. What an outer
scope forbids stays forbidden inside, in macros and in functions with `<>` as well. `mem`, `ffi` and
`asm` together are `unsafe`.

```rust
extern "C" { fn abs(x: i32) -> i32; }

#[try]
enum Option<T> { Some(T), None }

fn half(n: u32) -> Option<u32> { if n % 2 == 0 { Some(n / 2) } else { None } }

fn quarter(n: u32) -> Option<u32> { half(half(n)?) }

#[test]
fn attributes() {
    assert!(#[unsafe(ffi)] abs(-3) == 3);

    match quarter(12) { Some(n) => assert!(n == 3), None => panic!() }
}
```

`for x in v` also works for a type with `next(&mut self)` that returns such an enum.

## Constants and macros

A `const`, a `static` or the length of an array can call `const fn`. A macro is a function that runs
in the same engine, takes expressions and returns one. Names in a quotation cannot clash with those
of the caller. Both have a limit of steps, and give the same result on each run.

```rust
const fn power(base: u64, n: u32) -> u64 {
    let mut result = 1u64;

    for i in 0..n { result *= base; }

    result
}

const BIG: u64 = power(3, 20);

macro repeat3(x: Expr) -> Expr {
    let mut all = quote { 0 };

    for i in 0..3 { all = quote { $all + $x }; }

    all
}

#[test]
fn compiled() {
    assert!(BIG == 3486784401);
    assert!(repeat3!(5) == 15);
}
```

## Modules and packages

The file `src/math/area.em` is the module `math::area`; nothing declares it. `pub` makes a name
visible outside its module. A package has a file `lem.em`, which only contains inner attributes:

```text
#![package("app", "0.1.0")]
#![depend(maths = "../maths")]
#![link("z")]
#![forbid(ffi)]
```

`src/main.em` is the program, and `src/lib.em` what other packages see.

## Missing

These parts of the plan are not there yet:

- Suspension: coroutines, generators and asynchronous functions.
- `simd<T, N>`, `atomic<T>` and assembly. Their features exist, but nothing uses them.
- Macros for items, attributes, derives and types, and reflection. `derive` only knows `Copy`.
- Closures, pointers to functions, and traits as types.
- Conditional compilation, and attributes for layout, linkage and vectors.
- References stored behind references, so there is no `Vec<&T>`.
- Information for debuggers.
- Checks of a generic function before it is used, and of the `pre` and `unsafe` of an `impl` against
  its trait. Wrong calls are found when the function is used with a type.
- Packages from the network. `depend` takes folders.
- Systems other than Linux.

An expression with many thousand `&&` in a row takes quadratic time.
