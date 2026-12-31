// What integers can do, besides the operators. `+% -% *%` wrap, and `__add_over` and the other
// functions of the compiler tell or stop at the ends.

impl int {
    pub const BITS: u32 = (__size::<Self>() * 8) as u32;
    // The smallest number, which has only the sign bit, or 0 if there is no sign.
    pub const MIN: Self = if (0 as Self) -% 1 < 0 {
        (1 as Self) << (__size::<Self>() * 8 - 1) as u32
    } else {
        0
    };
    pub const MAX: Self = !Self::MIN;

    pub const fn min(self, other: Self) -> Self {
        __min(self, other)
    }

    pub const fn max(self, other: Self) -> Self {
        __max(self, other)
    }

    #[pre(low <= high)]
    pub const fn clamp(self, low: Self, high: Self) -> Self {
        __min(__max(self, low), high)
    }

    // The distance from zero. `MIN` of a type with a sign has none in it.
    pub const fn abs(self) -> Self {
        if self < 0 {
            0 - self
        } else {
            self
        }
    }

    // The distance between two numbers, which has to fit into the type.
    pub const fn diff(self, other: Self) -> Self {
        __max(self, other) - __min(self, other)
    }

    // Ends the program if the result does not fit, as `*` does.
    pub const fn pow(self, exponent: u32) -> Self {
        let mut base = self;
        let mut left = exponent;
        let mut all: Self = 1;

        while left > 0 {
            if left & 1 == 1 {
                all *= base;
            }

            left = left >> 1;

            // The last square is not needed, and might not fit.
            if left > 0 {
                base *= base;
            }
        }

        all
    }

    // Division rounded up.
    pub const fn div_up(self, by: Self) -> Self {
        let q = self / by;

        if self % by != 0 && (self < 0) == (by < 0) {
            q + 1
        } else {
            q
        }
    }
}
