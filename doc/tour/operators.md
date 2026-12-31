# Operators

On this page: how to give your type `+`, `==`, `<` and the others.

## An operator is a trait

`a + b` calls the function `add` of the trait `Add`. An `impl` gives the operator to your type.

```rust
#[derive(Copy)]
struct Vec2 {
    x: i32,
    y: i32,
}

impl Add for Vec2 {
    fn add(self, other: Vec2) -> Vec2 {
        Vec2 {
            x: self.x + other.x,
            y: self.y + other.y,
        }
    }
}

#[test]
fn adding() {
    let a = Vec2 { x: 1, y: 2 } + Vec2 { x: 3, y: 4 };

    assert!(a.x == 4 && a.y == 6);
}
```

The other side and the result can have any type, as `Mul` with a number below.

## Another type on the right

```rust
struct Vec2 {
    x: i32,
    y: i32,
}

impl Mul for Vec2 {
    fn mul(self, by: i32) -> Vec2 {
        Vec2 { x: self.x * by, y: self.y * by }
    }
}

#[test]
fn scaled() {
    let a = Vec2 { x: 1, y: 2 } * 3;

    assert!(a.x == 3 && a.y == 6);
}
```

`a += b` uses `AddAssign` if there is one, and else does `a = a + b`.

## Comparing

`==` and `!=` come from `Equal`. `<`, `<=`, `>`, `>=` and `<=>` come from `Order`. Most of the time
a [derive](derives.md) writes both.

```rust
#[derive(Equal, Order)]
struct Version {
    major: u32,
    minor: u32,
}

#[test]
fn newer() {
    let old = Version { major: 1, minor: 9 };
    let new = Version { major: 2, minor: 0 };

    assert!(old < new && old != new);
}
```

An impl can take another type, if a reference to the own type becomes one to it by `Deref`. So a
`Vec<u8>` compares with a list, as in `v == [1, 2]`, and still with another `Vec<u8>`:

```rust
#[derive(Debug)]
struct Meters {
    n: u32,
}

impl Deref for Meters {
    fn deref(&self) -> &u32 {
        &self.n
    }
}

impl Equal for Meters {
    fn equal(&self, other: &u32) -> bool {
        self.n == *other
    }
}

#[test]
fn compares() {
    let (a, b) = (Meters { n: 5 }, Meters { n: 6 });

    assert!(a == 5 && a != 6 && a != b);
}
```

`Order` compares the fields in the order in which they are written.

## <=>

`a <=> b` says how two values compare: `Less`, `Same` or `Greater`. An `Order` of your own returns
one of them.

```rust
struct Length(u32);

impl Order for Length {
    fn order(&self, other: &Length) -> Ordering {
        self.0 <=> other.0
    }
}

#[test]
fn lengths() {
    assert!(Length(1) < Length(2));
}
```

`x.then(y)` takes `y` when `x` is `Same`, for comparing two keys in turn.

## Indices and `*`

`Index` and `IndexMut` give `a[i]`, and `Deref` and `DerefMut` give `*a`.

```rust
struct Row([u32; 4]);

impl Index for Row {
    fn index(&self, at: usize) -> &u32 {
        &self.0[at]
    }
}

#[test]
fn indexed() {
    let r = Row([9, 8, 7, 6]);

    assert!(r[1] == 8);
}
```

An index is always a `usize`. What `Deref` returns is also found by fields, methods and loops, so a
type can stand for what is in it, as [`Box`](../cask/heap.md) does.

The full table is in the [reference](../ref/ops.md#traits-for-operators).

Next: [Closures](closures.md).
