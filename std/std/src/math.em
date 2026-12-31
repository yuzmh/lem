// Sines, logarithms and powers, by the library for C. Square roots and rounding are in `core`, as
// methods of floats.
//
// An `f32` is computed as one, and all others as an `f64`. All angles are in radians.

// Makes a function for each name here, from that of C for an `f64` and that for an `f32`.
macro of_one(all: [Expr]) -> Items {
    let mut out: Items = quote {};

    for i in 0..all.len() / 3 {
        let name = all[3 * i];
        let double = all[3 * i + 1];
        let single = all[3 * i + 2];

        out = out
            + quote {
                #[inline]
                pub fn $name<T>(x: T) -> T {
                    #[unsafe(ffi)]
                    if __size::<T>() == 4 {
                        os::math::$single(x as f32) as T
                    } else {
                        os::math::$double(x as f64) as T
                    }
                }
            };
    }

    out
}

// The same for functions of two numbers.
macro of_two(all: [Expr]) -> Items {
    let mut out: Items = quote {};

    for i in 0..all.len() / 3 {
        let name = all[3 * i];
        let double = all[3 * i + 1];
        let single = all[3 * i + 2];

        out = out
            + quote {
                #[inline]
                pub fn $name<T>(x: T, y: T) -> T {
                    #[unsafe(ffi)]
                    if __size::<T>() == 4 {
                        os::math::$single(x as f32, y as f32) as T
                    } else {
                        os::math::$double(x as f64, y as f64) as T
                    }
                }
            };
    }

    out
}

// `ln_1p` is `ln(1 + x)`, and `exp_m1` is `exp(x) - 1`, both exact for a small `x`.
of_one!(
    sin, sin, sinf,
    cos, cos, cosf,
    tan, tan, tanf,
    asin, asin, asinf,
    acos, acos, acosf,
    atan, atan, atanf,
    sinh, sinh, sinhf,
    cosh, cosh, coshf,
    tanh, tanh, tanhf,
    exp, exp, expf,
    exp2, exp2, exp2f,
    exp_m1, expm1, expm1f,
    ln, log, logf,
    log2, log2, log2f,
    log10, log10, log10f,
    ln_1p, log1p, log1pf,
    cbrt, cbrt, cbrtf
);

// `atan2(y, x)` is the angle of a point, from -PI to PI, and `hypot(a, b)` the longest side of a
// triangle with a right angle.
of_two!(
    pow, pow, powf,
    atan2, atan2, atan2f,
    hypot, hypot, hypotf
);
