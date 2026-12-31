// What bytes of ASCII can do.

impl u8 {
    #[inline]
    pub const fn ascii(self) -> bool {
        self < 128
    }

    #[inline]
    pub const fn digit(self) -> bool {
        self -% '0' < 10
    }

    #[inline]
    pub const fn lower(self) -> bool {
        self -% 'a' < 26
    }

    #[inline]
    pub const fn upper(self) -> bool {
        self -% 'A' < 26
    }

    #[inline]
    pub const fn alpha(self) -> bool {
        (self | 32).lower()
    }

    #[inline]
    pub const fn alnum(self) -> bool {
        self.alpha() || self.digit()
    }

    // A space, a tab, an end of a line, or a form feed.
    #[inline]
    pub const fn space(self) -> bool {
        self == ' ' || self -% 9 < 5 && self != 11
    }

    #[inline]
    pub const fn lc(self) -> u8 {
        if self.upper() {
            self | 32
        } else {
            self
        }
    }

    #[inline]
    pub const fn uc(self) -> u8 {
        if self.lower() {
            self ^ 32
        } else {
            self
        }
    }

    // The value as a digit of a base up to 36.
    #[inline]
    pub const fn val(self, base: u32) -> Option<u32> {
        let x = if self.digit() {
            (self - '0') as u32
        } else if self.alpha() {
            ((self | 32) - 'a') as u32 + 10
        } else {
            return None;
        };

        if x < base {
            Some(x)
        } else {
            None
        }
    }
}
