// Whole numbers of up to 4096 bits, for the exact forms of floats.

pub struct Big {
    limbs: [u64; 64],
    n: usize,
}

impl Big {
    pub const fn new(x: u64) -> Big {
        let mut all = Big {
            limbs: [0; 64],
            n: 1,
        };

        all.limbs[0] = x;
        all
    }

    // A second one with the same value.
    pub const fn copy(&self) -> Big {
        Big {
            limbs: self.limbs,
            n: self.n,
        }
    }

    pub const fn iszero(&self) -> bool {
        self.n == 1 && self.limbs[0] == 0
    }

    pub const fn bitlength(&self) -> u32 {
        (self.n - 1) as u32 * 64 + 64 - self.limbs[self.n - 1].leadingzeros()
    }

    // Becomes `self * by + add`.
    pub const fn muladd(&mut self, by: u64, add: u64) {
        let mut carry = add as u128;

        for i in 0..self.n {
            let x = (self.limbs[i] as u128) *% (by as u128) +% carry;

            self.limbs[i] = x as u64;
            carry = x >> 64;
        }

        if carry != 0 {
            self.limbs[self.n] = carry as u64;
            self.n += 1;
        }
    }

    // Becomes `self * 10^k`.
    pub const fn scale(&mut self, k: u32) {
        let mut left = k;

        while left >= 19 {
            self.muladd(10000000000000000000, 0);
            left -= 19;
        }

        self.muladd(10u64.pow(left), 0);
    }

    // Divides by a number that is not zero, and returns the rest.
    pub const fn divide(&mut self, by: u64) -> u64 {
        let mut rest = 0u128;
        let mut i = self.n;

        while i > 0 {
            i -= 1;

            let x = rest << 64 | self.limbs[i] as u128;

            self.limbs[i] = (x / by as u128) as u64;
            rest = x % by as u128;
        }

        self.trim();
        rest as u64
    }

    pub const fn shiftleft(&mut self, k: u32) {
        if self.iszero() {
            return;
        }

        let words = (k / 64) as usize;
        let small = k % 64;
        let mut i = self.n + words + 1;

        while i > words {
            i -= 1;

            let high = if i - words < self.n {
                self.limbs[i - words]
            } else {
                0
            };
            let low = if i > words && i - words - 1 < self.n {
                self.limbs[i - words - 1]
            } else {
                0
            };

            self.limbs[i] = if small == 0 {
                high
            } else {
                high << small | low >> (64 - small)
            };
        }

        while i > 0 {
            i -= 1;
            self.limbs[i] = 0;
        }

        self.n += words + 1;
        self.trim();
    }

    pub const fn shiftright1(&mut self) {
        for i in 0..self.n {
            let above = if i + 1 < self.n { self.limbs[i + 1] } else { 0 };

            self.limbs[i] = self.limbs[i] >> 1 | above << 63;
        }

        self.trim();
    }

    pub const fn atleast(&self, other: &Big) -> bool {
        if self.n != other.n {
            return self.n > other.n;
        }

        let mut i = self.n;

        while i > 0 {
            i -= 1;

            if self.limbs[i] != other.limbs[i] {
                return self.limbs[i] > other.limbs[i];
            }
        }

        true
    }

    // Takes away a number that is not larger.
    pub const fn subtract(&mut self, other: &Big) {
        let mut borrow = false;

        for i in 0..self.n {
            let x = if i < other.n { other.limbs[i] } else { 0 };
            let (first, one) = self.limbs[i].overflowingsub(x);
            let (second, two) = first.overflowingsub(borrow as u64);

            self.limbs[i] = second;
            borrow = one || two;
        }

        self.trim();
    }

    const fn trim(&mut self) {
        while self.n > 1 && self.limbs[self.n - 1] == 0 {
            self.n -= 1;
        }
    }
}
