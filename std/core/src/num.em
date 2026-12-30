// What the integers can do, for each of their types.

impl int {
    pub const fn signed() -> bool {
        (0 as Self) -% 1 < 0
    }

    // The number of bits of the type.
    pub const fn width() -> u32 {
        (size_of::<Self>() * 8) as u32
    }

    pub const fn minvalue() -> Self {
        if Self::signed() {
            (1 as Self) << Self::width() - 1
        } else {
            0
        }
    }

    pub const fn maxvalue() -> Self {
        !Self::minvalue()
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

    pub const fn unsignedabs(self) -> u128 {
        if self < 0 {
            0 -% (self as u128)
        } else {
            self as u128
        }
    }

    pub const fn signum(self) -> Self {
        if self == 0 {
            0
        } else if self < 0 {
            0 -% 1
        } else {
            1
        }
    }

    // The distance between two numbers, which has to fit into the type.
    pub const fn absdiff(self, other: Self) -> Self {
        if self < other {
            other - self
        } else {
            self - other
        }
    }

    pub const fn iseven(self) -> bool {
        self & 1 == 0
    }

    pub const fn isodd(self) -> bool {
        self & 1 != 0
    }

    // The number of bits that are one.
    pub const fn countones(self) -> u32 {
        if size_of::<Self>() <= 8 {
            ones(self as u64 & !0u64 >> 64 - Self::width())
        } else {
            let x = self as u128;

            ones(x as u64) +% ones((x >> 64) as u64)
        }
    }

    pub const fn countzeros(self) -> u32 {
        Self::width() -% self.countones()
    }

    // The zeros before the first one.
    pub const fn leadingzeros(self) -> u32 {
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
    pub const fn trailingzeros(self) -> u32 {
        if self == 0 {
            return Self::width();
        }

        (!self & (self -% 1)).countones()
    }

    pub const fn rotateleft(self, n: u32) -> Self {
        let width = Self::width();
        let k = n & width - 1;

        if k == 0 {
            return self;
        }

        // Each size on its own, so that LLVM sees one instruction.
        if size_of::<Self>() == 4 {
            let x = self as u32;

            (x << (k & 31) | x >> (32 - k & 31)) as Self
        } else if size_of::<Self>() == 8 {
            let x = self as u64;

            (x << (k & 63) | x >> (64 - k & 63)) as Self
        } else {
            let x = self as u128 & !0u128 >> 128 - width;

            (x << k | x >> width - k) as Self
        }
    }

    pub const fn rotateright(self, n: u32) -> Self {
        self.rotateleft(0 -% n)
    }

    pub const fn swapbytes(self) -> Self {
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

    pub const fn reversebits(self) -> Self {
        if size_of::<Self>() <= 8 {
            (reverse(self as u64) >> 64 - Self::width()) as Self
        } else {
            let x = self as u128;
            let low = reverse(x as u64) as u128;

            (low << 64 | reverse((x >> 64) as u64) as u128) as Self
        }
    }

    pub const fn ispoweroftwo(self) -> bool {
        self > 0 && self & (self -% 1) == 0
    }

    // The first power of two that is not below the number.
    pub const fn nextpoweroftwo(self) -> Self {
        if self <= 1 {
            return 1;
        }

        let k = Self::width() - (self - 1).leadingzeros();

        (2 as Self).pow(k)
    }

    // The wrapped result, and whether the true one did not fit.
    pub const fn overflowingadd(self, other: Self) -> (Self, bool) {
        let r = self +% other;
        let over = if Self::signed() {
            (self ^ r) & (other ^ r) < 0
        } else {
            r < self
        };

        (r, over)
    }

    pub const fn overflowingsub(self, other: Self) -> (Self, bool) {
        let r = self -% other;
        let over = if Self::signed() {
            (self ^ other) & (self ^ r) < 0
        } else {
            self < other
        };

        (r, over)
    }

    pub const fn overflowingmul(self, other: Self) -> (Self, bool) {
        let r = self *% other;

        // A product of two numbers of 32 bits fits into 64, and one of 64 into 128.
        let over = if size_of::<Self>() <= 4 {
            if Self::signed() {
                (self as i64) *% (other as i64) != r as i64
            } else {
                (self as u64) *% (other as u64) != r as u64
            }
        } else if size_of::<Self>() == 8 {
            if Self::signed() {
                (self as i128) *% (other as i128) != r as i128
            } else {
                (self as u128) *% (other as u128) != r as u128
            }
        } else if other == 0 {
            false
        } else if Self::signed() && other == 0 -% 1 {
            self != 0 && self == Self::minvalue()
        } else {
            r / other != self
        };

        (r, over)
    }

    pub const fn checkedadd(self, other: Self) -> Option<Self> {
        let (r, over) = self.overflowingadd(other);

        if over {
            None
        } else {
            Some(r)
        }
    }

    pub const fn checkedsub(self, other: Self) -> Option<Self> {
        let (r, over) = self.overflowingsub(other);

        if over {
            None
        } else {
            Some(r)
        }
    }

    pub const fn checkedmul(self, other: Self) -> Option<Self> {
        let (r, over) = self.overflowingmul(other);

        if over {
            None
        } else {
            Some(r)
        }
    }

    pub const fn checkeddiv(self, other: Self) -> Option<Self> {
        if other == 0 || Self::signed() && other == 0 -% 1 && self == Self::minvalue() {
            None
        } else {
            Some(self / other)
        }
    }

    pub const fn checkedrem(self, other: Self) -> Option<Self> {
        if other == 0 || Self::signed() && other == 0 -% 1 && self == Self::minvalue() {
            None
        } else {
            Some(self % other)
        }
    }

    pub const fn checkedneg(self) -> Option<Self> {
        (0 as Self).checkedsub(self)
    }

    pub const fn checkedpow(self, exponent: u32) -> Option<Self> {
        let mut base = self;
        let mut left = exponent;
        let mut all: Self = 1;

        while left > 0 {
            if left & 1 == 1 {
                all = all.checkedmul(base)?;
            }

            left = left >> 1;

            if left > 0 {
                base = base.checkedmul(base)?;
            }
        }

        Some(all)
    }

    // Ends the program if the result does not fit, as `*` does.
    pub const fn pow(self, exponent: u32) -> Self {
        self.checkedpow(exponent).get()
    }

    pub const fn wrappingpow(self, exponent: u32) -> Self {
        let mut base = self;
        let mut left = exponent;
        let mut all: Self = 1;

        while left > 0 {
            if left & 1 == 1 {
                all = all *% base;
            }

            left = left >> 1;
            base = base *% base;
        }

        all
    }

    // The closest number of the type, if the true result does not fit.
    pub const fn saturatingadd(self, other: Self) -> Self {
        let (r, over) = self.overflowingadd(other);

        if !over {
            r
        } else if Self::signed() && other < 0 {
            Self::minvalue()
        } else {
            Self::maxvalue()
        }
    }

    pub const fn saturatingsub(self, other: Self) -> Self {
        let (r, over) = self.overflowingsub(other);

        if !over {
            r
        } else if Self::signed() && other < 0 {
            Self::maxvalue()
        } else {
            Self::minvalue()
        }
    }

    pub const fn saturatingmul(self, other: Self) -> Self {
        let (r, over) = self.overflowingmul(other);

        if !over {
            r
        } else if Self::signed() && (self < 0) != (other < 0) {
            Self::minvalue()
        } else {
            Self::maxvalue()
        }
    }

    // Division rounded up.
    pub const fn divceil(self, by: Self) -> Self {
        let q = self / by;

        if self % by != 0 && (self < 0) == (by < 0) {
            q + 1
        } else {
            q
        }
    }

    // Division rounded down, which is not to zero for numbers of different signs.
    pub const fn divfloor(self, by: Self) -> Self {
        let q = self / by;

        if self % by != 0 && (self < 0) != (by < 0) {
            q - 1
        } else {
            q
        }
    }

    // The rest that goes with `divfloor`. It has the sign of the divisor.
    pub const fn modfloor(self, by: Self) -> Self {
        let r = self % by;

        if r != 0 && (r < 0) != (by < 0) {
            r +% by
        } else {
            r
        }
    }

    // The largest number that divides both.
    pub const fn gcd(self, other: Self) -> Self {
        let mut a = self.unsignedabs();
        let mut b = other.unsignedabs();

        while b != 0 {
            let r = a % b;

            a = b;
            b = r;
        }

        a as Self
    }

    // The largest number whose square is not above this one.
    #[pre(self >= 0)]
    pub const fn isqrt(self) -> Self {
        if self < 2 {
            return self;
        }

        let n = self as u128;
        let mut x = 1u128 << (129 - n.leadingzeros()) / 2;

        loop {
            let next = (x + n / x) >> 1;

            if next >= x {
                break;
            }

            x = next;
        }

        x as Self
    }

    // The logarithm, rounded down.
    #[pre(self > 0)]
    pub const fn ilog2(self) -> u32 {
        Self::width() -% 1 -% self.leadingzeros()
    }

    #[pre(self > 0)]
    pub const fn ilog10(self) -> u32 {
        let mut left = self as u128;
        let mut n = 0u32;

        while left >= 10 {
            left = left / 10;
            n = n +% 1;
        }

        n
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

const fn reverse(x: u64) -> u64 {
    let x = (x >> 1 & 0x5555555555555555) | (x & 0x5555555555555555) << 1;
    let x = (x >> 2 & 0x3333333333333333) | (x & 0x3333333333333333) << 2;
    let x = (x >> 4 & 0x0f0f0f0f0f0f0f0f) | (x & 0x0f0f0f0f0f0f0f0f) << 4;

    swap64(x)
}
