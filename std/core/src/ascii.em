// What bytes of ASCII are.

impl u8 {
    pub const fn isascii(self) -> bool {
        self < 128
    }

    pub const fn isdigit(self) -> bool {
        self >= '0' && self <= '9'
    }

    pub const fn ishexdigit(self) -> bool {
        self.isdigit() || self.tolower() >= 'a' && self.tolower() <= 'f'
    }

    pub const fn islower(self) -> bool {
        self >= 'a' && self <= 'z'
    }

    pub const fn isupper(self) -> bool {
        self >= 'A' && self <= 'Z'
    }

    pub const fn isalphabetic(self) -> bool {
        self.islower() || self.isupper()
    }

    pub const fn isalphanumeric(self) -> bool {
        self.isalphabetic() || self.isdigit()
    }

    // A space, a tab, an end of a line, or a form feed.
    pub const fn iswhitespace(self) -> bool {
        self == ' ' || self >= 9 && self <= 13 && self != 11
    }

    pub const fn iscontrol(self) -> bool {
        self < 32 || self == 127
    }

    // A character that can be seen, without the space.
    pub const fn isgraphic(self) -> bool {
        self > 32 && self < 127
    }

    pub const fn ispunctuation(self) -> bool {
        self.isgraphic() && !self.isalphanumeric()
    }

    pub const fn tolower(self) -> u8 {
        if self.isupper() {
            self + 32
        } else {
            self
        }
    }

    pub const fn toupper(self) -> u8 {
        if self.islower() {
            self - 32
        } else {
            self
        }
    }

    // The value as a digit of a base up to 36.
    pub const fn todigit(self, base: u32) -> Option<u32> {
        let x = if self.isdigit() {
            (self - '0') as u32
        } else if self.isalphabetic() {
            (self.tolower() - 'a') as u32 + 10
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
