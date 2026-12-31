// What floats can do, and `%` and the square root without a library.

// What floats can do. `u` has the size of the float, and `mantissa` bits of it are the fraction.
macro floats(t: Type, u: Type, mantissa: Expr, digits: Expr) -> Items {
    quote {
        impl $t {
            // The bits of the fraction and of the exponent, and how many digits in decimal
            // survive the way into the type and back.
            pub const MANT: u32 = $mantissa;
            pub const EXP: u32 = (__size::<$t>() * 8) as u32 - 1 - $mantissa;
            pub const DIGITS: u32 = $digits;

            pub const INF: $t = __bits::<$t>((!0 as $u >> 1) & !((1 as $u << $mantissa) - 1));
            pub const NAN: $t = __bits::<$t>(!0 as $u >> 1);
            // The largest finite number, and the smallest one.
            pub const MAX: $t = __bits::<$t>(__bits::<$u>(Self::INF) - 1);
            pub const MIN: $t = 0.0 - Self::MAX;
            // The smallest positive number with all the digits of the type.
            pub const TINY: $t = __bits::<$t>(1 as $u << $mantissa);
            // What is between 1 and the next number.
            pub const EPS: $t = __bits::<$t>(
                (((1 as $u << (Self::EXP - 1)) - 1 - $mantissa) as $u) << $mantissa,
            );

            pub const PI: $t = 3.14159265358979323846264338327950288;
            pub const TAU: $t = 6.28318530717958647692528676655900577;
            pub const E: $t = 2.71828182845904523536028747135266250;
            pub const LN2: $t = 0.693147180559945309417232121458176568;
            pub const LN10: $t = 2.30258509299404568401799145468436421;
            pub const LOG2E: $t = 1.44269504088896340735992468100189214;
            pub const LOG10E: $t = 0.434294481903251827651128918916605082;
            pub const SQRT2: $t = 1.41421356237309504880168872420969808;

            pub const fn nan(self) -> bool {
                self != self
            }

            pub const fn finite(self) -> bool {
                self - self == 0.0
            }

            pub const fn abs(self) -> $t {
                __abs(self)
            }

            // The number with the sign of `of`.
            pub const fn sign(self, of: $t) -> $t {
                __sign(self, of)
            }

            // The smaller one, or the one that is a number.
            pub const fn min(self, other: $t) -> $t {
                if self < other || other != other { self } else { other }
            }

            pub const fn max(self, other: $t) -> $t {
                if self > other || other != other { self } else { other }
            }

            // The integer towards zero.
            pub const fn trunc(self) -> $t {
                __trunc(self)
            }

            pub const fn floor(self) -> $t {
                __floor(self)
            }

            pub const fn ceil(self) -> $t {
                __ceil(self)
            }

            // Halves go away from zero.
            pub const fn round(self) -> $t {
                __round(self)
            }

            #[when(root)]
            pub const fn sqrt(self) -> $t {
                __sqrt(self)
            }

            #[when(!root)]
            pub const fn sqrt(self) -> $t {
                soft_sqrt(self as f64) as $t
            }
        }
    }
}

floats!(f32, u32, 23, 6);
floats!(f64, u64, 52, 15);

// The parts of an `f64`: the first bit of its fraction, and the bits of infinity.
const ONE: u64 = 1 << 52;
const ENDLESS: u64 = 0x7ff << 52;

// The remainder of `a / b` towards zero, for `%` of all floats up to 64 bits. It is exact, as each
// step is one of integers.
#[rem]
const fn rem(a: f64, b: f64) -> f64 {
    let sign = __bits::<u64>(a) & 1 << 63;
    let mut x = __bits::<u64>(a) ^ sign;
    let mut y = __bits::<u64>(b) & !(1 << 63);

    if x < y && y <= ENDLESS {
        return a;
    }

    if y == 0 || x >= ENDLESS || y > ENDLESS {
        return f64::NAN;
    }

    // Both are integers times a power of two, and only the larger power has to go.
    let mut power = (y >> 52) as u32;
    let mut more = (x >> 52) as u32 -% power;

    x = x & (ONE - 1);
    y = y & (ONE - 1);

    if power > 0 {
        x = x | ONE;
        y = y | ONE;
    } else {
        // Without the first bit, the power is that of 1.
        power = 1;

        if more > 0 {
            x = x | ONE;
            more -%= 1;
        }
    }

    // 11 bits fit above the 53 of a fraction.
    while more > 11 {
        x = (x << 11) % y;
        more -%= 11;
    }

    x = (x << (more & 63)) % y;

    if x == 0 {
        return __bits::<f64>(sign);
    }

    // Back to 53 bits, if the power allows it.
    let up = x.clz() -% 11;

    if up < power {
        x = (x << (up & 63)) -% ONE | ((power -% up) as u64) << 52;
    } else {
        x = x << ((power -% 1) & 63);
    }

    __bits::<f64>(x | sign)
}

// The square root by integers, for processors without an instruction: the closest number to
// the true root. It is exact for an `f32`, too.
pub const fn soft_sqrt(x: f64) -> f64 {
    if x < 0.0 {
        return f64::NAN;
    }

    if x == 0.0 || !x.finite() {
        return x;
    }

    let b = __bits::<u64>(x);
    let mut exponent = (b >> 52) as i32 - 1023;
    let mut mantissa = b & 0x000fffffffffffff;

    if exponent == -1023 {
        let shift = mantissa.clz() - 11;

        mantissa = mantissa << shift;
        exponent = -1022 - shift as i32;
    } else {
        mantissa = mantissa | 1 << 52;
    }

    // An even exponent, so that it can be halved.
    if exponent & 1 != 0 {
        mantissa = mantissa << 1;
        exponent -= 1;
    }

    // The root of `mantissa * 2^54`, one bit for two bits of it, as with digits on paper.
    let mut root = 0u64;
    let mut rest = 0u64;

    for i in 0u32..54 {
        let next = if i < 27 {
            mantissa >> (52 - 2 * i) & 3
        } else {
            0
        };

        rest = rest << 2 | next;

        let try = root << 2 | 1;

        root = root << 1;

        if rest >= try {
            rest -= try;
            root = root | 1;
        }
    }

    // Round to even, with what was left over.
    let low = root & 1;

    root = root >> 1;

    if low == 1 && (rest != 0 || root & 1 == 1) {
        root += 1;
    }

    __bits::<f64>(root +% ((((exponent / 2) + 1022) as u64) << 52))
}
