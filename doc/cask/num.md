# Numbers

On this page: what integers and floats can do. The operators are in the
[tour](../tour/numbers.md).

## Integers

| Function                | Result                                      |
| ----------------------- | ------------------------------------------- |
| `u8::MIN`, `u8::MAX`    | the ends of the type                        |
| `u8::BITS`              | how many bits it has                        |
| `min max`               | the smaller and the larger                  |
| `clamp(low, high)`      | the number between the two                  |
| `abs()`, `diff(x)`      | distance from zero, and between two numbers |
| `pow(n)`                | the power; ends the program if too large    |
| `div_up(x)`             | division rounded up                         |
| `popcnt clz ctz`        | ones, zeros at the front, zeros at the end  |
| `rotl(n)`, `rotr(n)`    | bits turned around                          |
| `bswap()`, `bitrev()`   | the bytes, or bits, the other way round     |
| `log2()`                | the position of the highest one bit         |
| `pow2()`, `next_pow2()` | is it a power of two, and the next one      |

```rust
#[test]
fn integers() {
    same!(u8::MAX, 255);
    same!(10.clamp(0, 5), 5);
    same!(7u32.div_up(2), 4);
    same!(40u32.next_pow2(), 64);
    same!(12u8.popcnt(), 2);
}
```

To know whether a result fits, or to stop at the ends, use the
[functions of the compiler](../ref/native.md#integers):

```rust
#[test]
fn ends() {
    same!(__add_over(200u8, 56), (0, true));
    same!(__add_sat(200u8, 56), 255);
    same!(__sub_sat(3u8, 5), 0);
}
```

## Floats

| Function or constant                   | Result                          |
| -------------------------------------- | ------------------------------- |
| `min max abs`                          | as for integers                 |
| `sign(x)`                              | the number with the sign of `x` |
| `nan()`, `finite()`                    | what kind of number it is       |
| `floor ceil round trunc`               | rounding                        |
| `sqrt()`                               | the square root                 |
| `MIN MAX TINY EPS INF NAN`             | special numbers of the type     |
| `MANT EXP DIGITS`                      | the layout of the type          |
| `PI TAU E LN2 LN10 LOG2E LOG10E SQRT2` | numbers of math                 |

These are for `f32` and `f64`. A constant is named with its type, such as `f64::PI`.

```rust
#[test]
fn floats() {
    same!(f64::PI.floor(), 3.0);
    same!((-2.5f64).abs(), 2.5);
    same!(16.0f64.sqrt(), 4.0);
}
```

`TINY` is the smallest number with all digits, `EPS` the gap between 1 and the next number.
`sin`, `ln` and others are in the cask [`math`](math.md).

Next: [Slices](slices.md).
