# Math

Sines, logarithms and powers of floats. They are in `std::math`.

```rust
use std::math::{hypot, sin};

#[test]
fn functions() {
    assert!(sin(f64::PI / 2.0) == 1.0);
    assert!(hypot(3.0f32, 4.0) == 5.0);
}
```

Rounding, roots and constants such as `f64::PI` are in [`core`](num.md#floats) and need no `use`.

## Functions

| Function                | Result                                              |
| ----------------------- | --------------------------------------------------- |
| `sin cos tan`           | of an angle in radians                              |
| `asin acos atan`        | the angle                                           |
| `atan2(y, x)`           | the angle of a point, from `-PI` to `PI`            |
| `sinh cosh tanh`        | the hyperbolic ones                                 |
| `exp(x)`, `exp2(x)`     | `E` and 2 to the power of `x`                       |
| `ln log2 log10`         | logarithms                                          |
| `exp_m1(x)`, `ln_1p(x)` | `exp(x) - 1` and `ln(1 + x)`, exact for a small `x` |
| `pow(x, y)`             | `x` to the power of `y`; `x.pow(n)` is for integers |
| `cbrt(x)`               | the cube root                                       |
| `hypot(a, b)`           | the longest side of a triangle with a right angle   |

```rust
use std::math::{atan2, pow};

fn main() {
    println!("{}", pow(2.0, 0.5));
    println!("{}", atan2(1.0, 1.0) * 180.0 / f64::PI);
}
```

```text
1.4142135623730951
45
```

## Types and results

An `f32` is computed as one, and all other types as an `f64`. The functions come from the library
for C, so the last digit can differ between systems. A value that has no result gives NaN, such as
`ln(-1.0)`; `ln(0.0)` is minus infinity.

Next: [Floats](floats.md).
