// What the floats can do. `sqrt` and the rounding work without a library for C.

pub const PI: f64 = 3.14159265358979323846;
pub const E: f64 = 2.71828182845904523536;

impl float {
    pub const fn isnan(self) -> bool {
        self != self
    }

    pub const fn isfinite(self) -> bool {
        self - self == 0.0
    }

    pub const fn isinfinite(self) -> bool {
        !self.isnan() && !self.isfinite()
    }

    pub const fn abs(self) -> Self {
        if self > 0.0 {
            self
        } else {
            0.0 - self
        }
    }

    // The smaller one, or the one that is a number.
    pub const fn min(self, other: Self) -> Self {
        if self < other || other != other {
            self
        } else {
            other
        }
    }

    pub const fn max(self, other: Self) -> Self {
        if self > other || other != other {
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
}

// All that needs the bits of a float: `u` has its size, `mantissa` bits of its fraction, and its
// exponent is stored with `bias` added.
macro floats(t: Type, u: Type, mantissa: Expr, bias: Expr, root: Expr) -> Items {
    quote {
        impl $t {
            pub const fn infinity() -> $t {
                bits::<$t>((!0 as $u >> 1) & !((1 as $u << $mantissa) - 1))
            }

            pub const fn nan() -> $t {
                bits::<$t>(!0 as $u >> 1)
            }

            pub const fn maxvalue() -> $t {
                bits::<$t>(bits::<$u>(Self::infinity()) - 1)
            }

            pub const fn minvalue() -> $t {
                0.0 - Self::maxvalue()
            }

            // The distance from 1 to the next number.
            pub const fn epsilon() -> $t {
                bits::<$t>(($bias - $mantissa) as $u << $mantissa)
            }

            // The number with the sign of `sign`.
            pub const fn copysign(self, sign: $t) -> $t {
                let high = !(!0 as $u >> 1);

                bits::<$t>((bits::<$u>(self) & !high) | (bits::<$u>(sign) & high))
            }

            // An order of all values: -nan, -inf, the numbers, -0.0, 0.0, inf, nan.
            pub const fn totalorder(&self, other: &$t) -> Ordering {
                let flip = !0 as $u >> 1;
                let top = !flip;
                let a = bits::<$u>(*self);
                let b = bits::<$u>(*other);
                let x = if a & top != 0 { a ^ flip } else { a };
                let y = if b & top != 0 { b ^ flip } else { b };

                (x ^ top) <=> (y ^ top)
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

            // What `trunc` leaves out.
            pub const fn fract(self) -> $t {
                self - self.trunc()
            }

            pub fn sqrt(self) -> $t {
                $root(self)
            }
        }
    }
}

#[when(arch == "x86_64")]
fn root64(x: f64) -> f64 {
    let r: f64;

    #[unsafe(asm)]
    asm!("sqrtsd xmm0, xmm1", out("xmm0") r, in("xmm1") x);

    r
}

#[when(arch == "x86_64")]
fn root32(x: f32) -> f32 {
    let r: f32;

    #[unsafe(asm)]
    asm!("sqrtss xmm0, xmm1", out("xmm0") r, in("xmm1") x);

    r
}

#[when(arch == "aarch64")]
fn root64(x: f64) -> f64 {
    let r: f64;

    #[unsafe(asm)]
    asm!("fsqrt d0, d1", out("d0") r, in("d1") x);

    r
}

#[when(arch == "aarch64")]
fn root32(x: f32) -> f32 {
    let r: f32;

    #[unsafe(asm)]
    asm!("fsqrt s0, s1", out("s0") r, in("s1") x);

    r
}

#[when(arch != "x86_64" && arch != "aarch64")]
fn root64(x: f64) -> f64 {
    softroot(x)
}

#[when(arch != "x86_64" && arch != "aarch64")]
fn root32(x: f32) -> f32 {
    softroot(x as f64) as f32
}

floats!(f32, u32, 23, 127, root32);
floats!(f64, u64, 52, 1023, root64);

// The square root by integers, for processors whose instruction is not named above. It is
// exact: the closest number to the true root.
pub const fn softroot(x: f64) -> f64 {
    if x < 0.0 {
        return f64::nan();
    }

    if x == 0.0 || !x.isfinite() {
        return x;
    }

    let b = bits::<u64>(x);
    let mut exponent = (b >> 52) as i32 - 1023;
    let mut mantissa = b & 0x000fffffffffffff;

    if exponent == -1023 {
        let shift = mantissa.leadingzeros() - 11;

        mantissa = mantissa << shift;
        exponent = -1022 - shift as i32;
    } else {
        mantissa = mantissa | 1 << 52;
    }

    // An even exponent, so that it can be halved.
    let odd = exponent.modfloor(2);
    let n = (mantissa as u128) << (54 + odd) as u32;
    let mut root = n.isqrt() as u64;

    // Round to even, with what the integer root left over.
    let low = root & 1;
    let exact = (root as u128) * (root as u128) == n;

    root = root >> 1;

    if low == 1 && (!exact || root & 1 == 1) {
        root += 1;
    }

    bits::<f64>(root +% ((((exponent - odd) / 2 + 1022) as u64) << 52))
}
