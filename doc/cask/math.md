# Math

On this page: sines, logarithms and powers.

`std::math` has these functions for floats. Rounding, roots and constants such as `f64::PI` are
in [`core`](num.md#floats), and need no `use`.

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
use std::math::{hypot, sin};

#[test]
fn functions() {
    assert!(sin(f64::PI / 2.0) == 1.0);
    assert!(hypot(3.0f32, 4.0) == 5.0);
}
```

They come from the library for C. An `f32` is computed as one, and all other types as an `f64`. The
last digit can differ between systems.

Next: [json](json.md).
