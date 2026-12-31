// Values from texts. Those of floats are in `std`, as they need a library for C.

pub trait Parse {
    fn parse(text: &str) -> Option<Self>;
}

impl str {
    // The value that the whole text stands for.
    pub fn parse<T: Parse>(&self) -> Option<T> {
        T::parse(self)
    }
}

impl Parse for bool {
    fn parse(text: &str) -> Option<bool> {
        if text == "true" {
            Some(true)
        } else if text == "false" {
            Some(false)
        } else {
            None
        }
    }
}

impl Parse for int {
    fn parse(text: &str) -> Option<Self> {
        Self::parse_base(text, 10)
    }
}

impl int {
    // A number with an optional sign, and digits of a base from 2 to 36.
    #[pre(base >= 2 && base <= 36)]
    pub const fn parse_base(text: &str, base: u32) -> Option<Self> {
        let all = text.bytes();
        let is_signed = (0 as Self) -% 1 < 0;
        let minus = all.len() > 0 && all[0] == '-';
        let mut at = 0usize;

        if all.len() > 0 && (all[0] == '-' || all[0] == '+') {
            at = 1;
        }

        if at == all.len() || minus && !is_signed {
            return None;
        }

        let mut n: Self = 0;

        for i in at..all.len() {
            let digit = all[i].to_digit(base)? as Self;

            n = n.checked_mul(base as Self)?;
            // Below zero there is one number more than above it.
            n = if minus {
                n.checked_sub(digit)?
            } else {
                n.checked_add(digit)?
            };
        }

        Some(n)
    }
}
