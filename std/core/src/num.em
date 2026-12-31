// What the numbers can do. Nothing here needs a library for C.

use mem::bits;

pub const PI: f64 = 3.14159265358979323846;
pub const E: f64 = 2.71828182845904523536;

// Whether a product of 128 bits needs no library.
#[when(word == "64")]
const WIDE: bool = true;

#[when(word != "64")]
const WIDE: bool = false;

impl int {
    const fn signed() -> bool {
        (0 as Self) -% 1 < 0
    }

    // The number of bits of the type.
    const fn width() -> u32 {
        (size_of::<Self>() * 8) as u32
    }

    pub const fn min_value() -> Self {
        if Self::signed() {
            (1 as Self) << Self::width() - 1
        } else {
            0
        }
    }

    pub const fn max_value() -> Self {
        !Self::min_value()
    }

    pub const fn min(self, other: Self) -> Self {
        if other < self {
            other
        } else {
            self
        }
    }

    pub const fn max(self, other: Self) -> Self {
        if other < self {
            self
        } else {
            other
        }
    }

    #[pre(low <= high)]
    pub const fn clamp(self, low: Self, high: Self) -> Self {
        if self < low {
            low
        } else if self > high {
            high
        } else {
            self
        }
    }

    // The distance from zero. The smallest number of a type with a sign has none in it.
    pub const fn abs(self) -> Self {
        if self < 0 {
            0 - self
        } else {
            self
        }
    }

    // The distance between two numbers, which has to fit into the type.
    pub const fn abs_diff(self, other: Self) -> Self {
        if self < other {
            other - self
        } else {
            self - other
        }
    }

    // The number of bits that are one.
    pub const fn count_ones(self) -> u32 {
        if size_of::<Self>() <= 8 {
            ones(self as u64 & !0u64 >> 64 - Self::width())
        } else {
            let x = self as u128;

            ones(x as u64) +% ones((x >> 64) as u64)
        }
    }

    // The zeros before the first one.
    pub const fn leading_zeros(self) -> u32 {
        if size_of::<Self>() <= 8 {
            let x = self as u64 & !0u64 >> 64 - Self::width();

            leading(x) -% (64 -% Self::width())
        } else {
            let x = self as u128;
            let high = (x >> 64) as u64;

            if high != 0 {
                leading(high)
            } else {
                64 +% leading(x as u64)
            }
        }
    }

    // The zeros behind the last one.
    pub const fn trailing_zeros(self) -> u32 {
        if self == 0 {
            return Self::width();
        }

        (!self & (self -% 1)).count_ones()
    }

    pub const fn rotate_left(self, n: u32) -> Self {
        // Each size on its own, so that LLVM sees one instruction.
        if size_of::<Self>() == 4 {
            let x = self as u32;

            (x << (n & 31) | x >> (0 -% n & 31)) as Self
        } else if size_of::<Self>() == 8 {
            let x = self as u64;

            (x << (n & 63) | x >> (0 -% n & 63)) as Self
        } else {
            let width = Self::width();
            let x = self as u128 & !0u128 >> 128 - width;

            (x << (n & width - 1) | x >> (0 -% n & width - 1)) as Self
        }
    }

    pub const fn rotate_right(self, n: u32) -> Self {
        self.rotate_left(0 -% n)
    }

    pub const fn swap_bytes(self) -> Self {
        if size_of::<Self>() == 1 {
            self
        } else if size_of::<Self>() == 2 {
            let x = self as u16;

            (x << 8 | x >> 8) as Self
        } else if size_of::<Self>() == 4 {
            swap32(self as u32) as Self
        } else if size_of::<Self>() == 8 {
            swap64(self as u64) as Self
        } else {
            let x = self as u128;
            let low = swap64(x as u64) as u128;

            (low << 64 | swap64((x >> 64) as u64) as u128) as Self
        }
    }

    pub const fn is_power_of_two(self) -> bool {
        self > 0 && self & (self -% 1) == 0
    }

    // The first power of two that is not below the number.
    pub const fn next_power_of_two(self) -> Self {
        if self <= 1 {
            return 1;
        }

        (2 as Self).pow(Self::width() - (self - 1).leading_zeros())
    }

    // The logarithm to the base 2, rounded down.
    #[pre(self > 0)]
    pub const fn ilog2(self) -> u32 {
        Self::width() -% 1 -% self.leading_zeros()
    }

    // Division rounded up.
    pub const fn div_ceil(self, by: Self) -> Self {
        let q = self / by;

        if self % by != 0 && (self < 0) == (by < 0) {
            q + 1
        } else {
            q
        }
    }

    // The wrapped result, and whether the true one did not fit.
    pub const fn overflowing_add(self, other: Self) -> (Self, bool) {
        let r = self +% other;
        let over = if Self::signed() {
            (self ^ r) & (other ^ r) < 0
        } else {
            r < self
        };

        (r, over)
    }

    pub const fn overflowing_sub(self, other: Self) -> (Self, bool) {
        let r = self -% other;
        let over = if Self::signed() {
            (self ^ other) & (self ^ r) < 0
        } else {
            self < other
        };

        (r, over)
    }

    pub const fn overflowing_mul(self, other: Self) -> (Self, bool) {
        let r = self *% other;

        // A product of two numbers of 32 bits fits into 64, and one of 64 into 128, if the
        // processor can multiply to that. Else a division tells.
        let over = if size_of::<Self>() <= 4 {
            if Self::signed() {
                (self as i64) *% (other as i64) != r as i64
            } else {
                (self as u64) *% (other as u64) != r as u64
            }
        } else if size_of::<Self>() == 8 && WIDE {
            if Self::signed() {
                (self as i128) *% (other as i128) != r as i128
            } else {
                (self as u128) *% (other as u128) != r as u128
            }
        } else if other == 0 {
            false
        } else if Self::signed() && other == 0 -% 1 {
            self == Self::min_value()
        } else {
            r / other != self
        };

        (r, over)
    }

    pub const fn checked_add(self, other: Self) -> Option<Self> {
        let (r, over) = self.overflowing_add(other);

        if over {
            None
        } else {
            Some(r)
        }
    }

    pub const fn checked_sub(self, other: Self) -> Option<Self> {
        let (r, over) = self.overflowing_sub(other);

        if over {
            None
        } else {
            Some(r)
        }
    }

    pub const fn checked_mul(self, other: Self) -> Option<Self> {
        let (r, over) = self.overflowing_mul(other);

        if over {
            None
        } else {
            Some(r)
        }
    }

    pub const fn checked_div(self, other: Self) -> Option<Self> {
        if other == 0 || Self::signed() && other == 0 -% 1 && self == Self::min_value() {
            None
        } else {
            Some(self / other)
        }
    }

    pub const fn checked_rem(self, other: Self) -> Option<Self> {
        if other == 0 || Self::signed() && other == 0 -% 1 && self == Self::min_value() {
            None
        } else {
            Some(self % other)
        }
    }

    pub const fn checked_pow(self, exponent: u32) -> Option<Self> {
        let mut base = self;
        let mut left = exponent;
        let mut all: Self = 1;

        while left > 0 {
            if left & 1 == 1 {
                all = all.checked_mul(base)?;
            }

            left = left >> 1;

            if left > 0 {
                base = base.checked_mul(base)?;
            }
        }

        Some(all)
    }

    // Ends the program if the result does not fit, as `*` does.
    pub const fn pow(self, exponent: u32) -> Self {
        self.checked_pow(exponent).get()
    }

    // The closest number of the type, if the true result does not fit.
    pub const fn saturating_add(self, other: Self) -> Self {
        let (r, over) = self.overflowing_add(other);

        if !over {
            r
        } else if Self::signed() && other < 0 {
            Self::min_value()
        } else {
            Self::max_value()
        }
    }

    pub const fn saturating_sub(self, other: Self) -> Self {
        let (r, over) = self.overflowing_sub(other);

        if !over {
            r
        } else if Self::signed() && other < 0 {
            Self::max_value()
        } else {
            Self::min_value()
        }
    }

    pub const fn saturating_mul(self, other: Self) -> Self {
        let (r, over) = self.overflowing_mul(other);

        if !over {
            r
        } else if Self::signed() && (self < 0) != (other < 0) {
            Self::min_value()
        } else {
            Self::max_value()
        }
    }
}

// The bits of 64 that are one.
const fn ones(x: u64) -> u32 {
    let x = x -% (x >> 1 & 0x5555555555555555);
    let x = (x & 0x3333333333333333) +% (x >> 2 & 0x3333333333333333);
    let x = x +% (x >> 4) & 0x0f0f0f0f0f0f0f0f;

    (x *% 0x0101010101010101 >> 56) as u32
}

// The zeros before the first one. LLVM makes one instruction of the loop.
#[post(result <= 64)]
const fn leading(x: u64) -> u32 {
    let mut left = x;
    let mut n = 64u32;

    while left != 0 {
        left = left >> 1;
        n = n -% 1;
    }

    n
}

const fn swap32(x: u32) -> u32 {
    x >> 24 | (x >> 8 & 0xff00) | (x << 8 & 0xff0000) | x << 24
}

const fn swap64(x: u64) -> u64 {
    (swap32(x as u32) as u64) << 32 | swap32((x >> 32) as u32) as u64
}

// What needs the bits of a float: `u` has its size, and `mantissa` bits of it are the
// fraction. The exponent is stored with `bias` added.
macro floats(t: Type, u: Type, mantissa: Expr, bias: Expr) -> Items {
    quote {
        impl $t {
            pub const fn infinity() -> $t {
                bits::<$t>((!0 as $u >> 1) & !((1 as $u << $mantissa) - 1))
            }

            pub const fn nan() -> $t {
                bits::<$t>(!0 as $u >> 1)
            }

            pub const fn max_value() -> $t {
                bits::<$t>(bits::<$u>(Self::infinity()) - 1)
            }

            pub const fn min_value() -> $t {
                0.0 - Self::max_value()
            }

            pub const fn is_nan(self) -> bool {
                self != self
            }

            pub const fn is_finite(self) -> bool {
                self - self == 0.0
            }

            pub const fn abs(self) -> $t {
                bits::<$t>(bits::<$u>(self) & (!0 as $u >> 1))
            }

            // The number with the sign of `sign`.
            pub const fn copysign(self, sign: $t) -> $t {
                let high = !(!0 as $u >> 1);

                bits::<$t>((bits::<$u>(self) & !high) | (bits::<$u>(sign) & high))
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
                let x = bits::<$u>(self);
                let exponent = (x << 1 >> ($mantissa + 1)) as i32 - $bias;

                if exponent >= $mantissa {
                    return self;
                }

                let keep = if exponent < 0 {
                    !(!0 as $u >> 1)
                } else {
                    !((1 as $u << $mantissa - exponent as u32) - 1)
                };

                bits::<$t>(x & keep)
            }

            pub const fn floor(self) -> $t {
                let t = self.trunc();

                if self < t { t - 1.0 } else { t }
            }

            pub const fn ceil(self) -> $t {
                let t = self.trunc();

                if self > t { t + 1.0 } else { t }
            }

            // Halves go away from zero.
            pub const fn round(self) -> $t {
                let t = self.trunc();

                if (self - t).abs() >= 0.5 { t + (1.0 as $t).copysign(self) } else { t }
            }

            #[when(root)]
            pub const fn sqrt(self) -> $t {
                root(self)
            }

            #[when(!root)]
            pub const fn sqrt(self) -> $t {
                soft_root(self as f64) as $t
            }
        }
    }
}

// The instruction of the processor for the square root of an `f32` or `f64`.
#[when(root)]
#[native]
const fn root<T>(x: T) -> T;

floats!(f32, u32, 23, 127);
floats!(f64, u64, 52, 1023);

// The parts of an `f64`: the first bit of its fraction, and the bits of infinity.
const ONE: u64 = 1 << 52;
const ENDLESS: u64 = 0x7ff << 52;

// The remainder of `a / b` towards zero, for `%` of all floats up to 64 bits. It is exact, as each
// step is one of integers.
#[rem]
const fn rem(a: f64, b: f64) -> f64 {
    let sign = bits::<u64>(a) & 1 << 63;
    let mut x = bits::<u64>(a) ^ sign;
    let mut y = bits::<u64>(b) & !(1 << 63);

    if x < y && y <= ENDLESS {
        return a;
    }

    if y == 0 || x >= ENDLESS || y > ENDLESS {
        return f64::nan();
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

    if more <= 11 {
        x = (x << (more & 63)) % y;
    } else {
        x = many(x, y, more);
    }

    if x == 0 {
        return bits::<f64>(sign);
    }

    // Back to 53 bits, if the power allows it.
    let up = x.leading_zeros() -% 11;

    if up < power {
        x = (x << (up & 63)) -% ONE | ((power -% up) as u64) << 52;
    } else {
        x = x << ((power -% 1) & 63);
    }

    bits::<f64>(x | sign)
}

// The remainder of `x * 2^more / y`, for numbers of up to 53 bits.
#[inline(never)]
const fn many(from: u64, by: u64, all: u32) -> u64 {
    // The bits at the end of `by` that are 0 leave room for larger steps.
    let low = by.trailing_zeros().min(52).min(all);
    let step = 11 + low;
    let y = by >> low;
    let part = !0u64 / y;
    let mut x = from % y;
    let mut more = all -% low;

    // `part` is `2^64 / y`, so a product is most of the quotient, which saves a division.
    while more > step {
        let times = x *% part >> 64 - step;

        x = (x << step) -% times *% y;
        more -%= step;

        while x >= y {
            x -%= y;
        }
    }

    (x << (more & 63)) % y << low
}

// The square root by integers, for processors without an instruction: the closest number to
// the true root. It is exact for an `f32`, too.
pub const fn soft_root(x: f64) -> f64 {
    if x < 0.0 {
        return f64::nan();
    }

    if x == 0.0 || !x.is_finite() {
        return x;
    }

    let b = bits::<u64>(x);
    let mut exponent = (b >> 52) as i32 - 1023;
    let mut mantissa = b & 0x000fffffffffffff;

    if exponent == -1023 {
        let shift = mantissa.leading_zeros() - 11;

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

    bits::<f64>(root +% ((((exponent / 2) + 1022) as u64) << 52))
}
