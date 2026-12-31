# Layout in memory

On this page: how big values are, and how to choose the order of fields.

## Size of a value

`__size::<T>()` gives the bytes of a type, and `__align::<T>()` what its address is a multiple of.
The `__` shows that the [compiler itself](../ref/native.md) provides these.

```rust
#[test]
fn sizes() {
    assert!(__size::<u32>() == 4 && __align::<u32>() == 4);
    assert!(__size::<[u8; 10]>() == 10);
}
```

## Field order

The compiler orders the fields of a struct to waste no space, whatever the order in the source.

```rust
struct Mixed {
    a: u8,
    b: u32,
    c: u8,
}

#[test]
fn small() {
    assert!(__size::<Mixed>() == 8);
}
```

## Enums

The number of a variant lies in a spare value of a field where it can, such as a `bool` or a
reference, so many enums cost nothing.

```rust
#[test]
fn free_tag() {
    assert!(__size::<Option<&u32>>() == __size::<&u32>());
}
```

## Choosing the layout

```rust
#[repr(c)]
struct AsInC {
    a: u8,
    b: u32,
    c: u8,
}

#[packed]
struct Tight {
    a: u8,
    b: u32,
    c: u8,
}

#[align(64)]
struct Line {
    a: u8,
}

#[test]
fn layouts() {
    assert!(__size::<AsInC>() == 12);
    assert!(__size::<Tight>() == 6);
    assert!(__align::<Line>() == 64);
}
```

| Attribute  | Meaning                                                          |
| ---------- | ---------------------------------------------------------------- |
| `repr(c)`  | the order and padding of C. Use it for every struct that C sees. |
| `packed`   | no padding                                                       |
| `align(n)` | begins at a multiple of `n`, a power of two up to 4096           |

Next: [Tasks](tasks.md).
