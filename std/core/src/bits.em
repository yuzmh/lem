// The bits of integers.

impl int {
    // The number of bits that are one.
    pub const fn popcnt(self) -> u32 {
        __popcount(self)
    }

    // The zeros before the first one.
    pub const fn clz(self) -> u32 {
        __clz(self)
    }

    // The zeros behind the last one.
    pub const fn ctz(self) -> u32 {
        __ctz(self)
    }

    // The bits turned by `n`, which counts modulo the width.
    pub const fn rotl(self, n: u32) -> Self {
        __rotl(self, n as Self)
    }

    pub const fn rotr(self, n: u32) -> Self {
        __rotr(self, n as Self)
    }

    // The bytes, or the bits, the other way round.
    pub const fn bswap(self) -> Self {
        __bswap(self)
    }

    pub const fn bitrev(self) -> Self {
        __bitrev(self)
    }

    // Whether the number is a power of two.
    pub const fn pow2(self) -> bool {
        self > 0 && self & (self -% 1) == 0
    }

    // The first power of two that is not below the number. Ends the program if there is none.
    pub const fn next_pow2(self) -> Self {
        if self <= 1 {
            return 1;
        }

        // Half of it always fits, and the product is checked.
        ((1 as Self) << Self::BITS - 1 - (self - 1).clz()) * 2
    }

    // The logarithm to the base 2, rounded down.
    #[pre(self > 0)]
    pub const fn log2(self) -> u32 {
        Self::BITS -% 1 -% self.clz()
    }
}
