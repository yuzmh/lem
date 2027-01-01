# Numbers

On this page: the types of numbers, what arithmetic does when a result does not fit, and how to
convert between types.

## Integers

An integer type says whether it has a sign, and how many bits it has.

| Without a sign | With a sign   | Range without a sign          |
| -------------- | ------------- | ----------------------------- |
| `u8`           | `i8`          | 0 to 255                      |
| `u16`          | `i16`         | 0 to 65535                    |
| `u32`          | `i32`         | 0 to about 4 thousand million |
| `u64`, `u128`  | `i64`, `i128` | large                         |
| `usize`        | `isize`       | as wide as an address         |

```rust
#[test]
fn integers() {
    let big = 1_000_000u32;
    let hex = 0xff;
    let bits = 0b101;

    assert!(big == 1000000 && hex == 255 && bits == 5);
}
```

`_` groups digits, `0x`, `0o` and `0b` write other bases, and a type may stand right behind a
number. A number without a type takes the one that its use asks for. If nothing asks, it is an
`i32`, or an `f64` if it has a point. A number inside an array or a tuple does not wait for a later
use: write `[1u32, 2]` if you mean `u32`.

`usize` is what a length or an index is.

## Characters

A character in single quotes is the number of its code.

```rust
#[test]
fn characters() {
    assert!('a' == 97 && '\n' == 10);

    let next = 'a' + 1;

    assert!(next == 'b');
}
```

There is no type of its own for characters.

## Overflow

`+`, `-` and `*` never give a wrong result in silence. If the result does not fit into the type, the
program ends.

```rust
#[inline(never)]
fn add(a: u8, b: u8) -> u8 {
    a + b
}

#[test(panic)]
fn too_much() {
    add(200, 100);
}
```

`#[test(panic)]` is a test that passes only if the program ends. `#[inline(never)]` keeps the
compiler from seeing the two numbers at once. In a program, the output is:

```text
this overflows
```

and the place in the source. This happens in every build, the fastest one too.

## Wrapping around

Sometimes wrapping around is what you want, as in a hash. Then write `+%`, `-%` or `*%`.

```rust
#[test]
fn wrap() {
    let top: u8 = 255;

    assert!(top +% 1 == 0);
    assert!(200u8 *% 2 == 144);
}
```

`+%=`, `-%=` and `*%=` assign, too. When you want to know whether it wrapped, or want the closest
number that fits, use [`__add_over` and `__add_sat`](../ref/native.md#integers).

## Division

Division of integers rounds toward zero, and `%` is the rest. Dividing by zero ends the program.

```rust
#[test]
fn divide() {
    assert!(7 / 2 == 3 && 7 % 2 == 1);
    assert!(-7 / 2 == -3 && -7 % 3 == -1);
}
```

If the compiler can see that the divisor is zero, it is an error: `this divides by zero`.

## Same types only

Both sides of an operator have the same type. Nothing is converted behind your back.

```melo
fn main() {
    let a = 1u8;
    let b = 2u16;
    let c = a + b; // error: the operands of `+` are `u8` and `u16`
}
```

## as

`as` converts a number to another type.

```rust
#[test]
fn convert() {
    let a = 1u8;
    let b = 1000u16;

    assert!(a as u16 + b == 1001);
    assert!(b as u8 == 232);
    assert!(3.9 as i32 == 3 && -1.0 as u8 == 0);
}
```

Going to a smaller integer keeps the lower bits, so `1000 as u8` is 232. A float goes toward zero,
and takes the nearest number of the type if it does not fit. All cases are in the
[table](../ref/types.md#conversions).

## Bits and comparisons

The other operators work as in most languages: `== != < <= > >=` compare, `&& || !` are for `bool`,
and `& | ^ ! << >>` work on bits.

```rust
#[test]
fn bits() {
    let flags = 0b0110u8;

    assert!(flags & 1 == 0);
    assert!(flags | 1 == 0b0111 && 1 << 4 == 16);
}
```

Unlike in C, `&`, `|` and `^` bind stronger than `==`, so `flags & 1 == 0` means `(flags & 1) == 0`.
The order of all operators is in the [reference](../ref/ops.md).

## Floats

`f32` and `f64` are numbers with a point.

```rust
#[test]
fn floats() {
    let half = 1.0 / 2.0;

    assert!(half == 0.5);
    assert!(0.1 + 0.2 != 0.3);
}
```

Floats are binary, so `0.1 + 0.2` is not exactly `0.3`, as in all languages that use them. Floats do
not end the program: `1.0 / 0.0` is infinity. There are also
`f16`, `f128` and, on x86, `f80`, which a file has to [enable](features.md#enable).

Next: [Control flow](flow.md).
