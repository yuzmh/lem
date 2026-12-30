// A value that may be missing.

use derive::names;

#[bare]
#[try]
#[gen]
#[derive(Clone, Copy, Debug, Equal, Hash, Order)]
pub enum Option<T> {
    Some(T),
    None,
}

impl Option<T> {
    pub const fn is_some(&self) -> bool {
        match *self {
            Some(_) => true,
            None => false,
        }
    }

    pub const fn is_none(&self) -> bool {
        !self.is_some()
    }

    // Returns the value, or ends the program if there is none.
    pub const fn get(self) -> T {
        match self {
            Some(x) => x,
            None => panic!(),
        }
    }

    // The same, but says `why` first.
    #[when(libc)]
    pub fn expect(self, why: &str) -> T {
        match self {
            Some(x) => x,
            None => {
                eprintln!(why);
                panic!()
            },
        }
    }

    pub const fn or(self, other: T) -> T {
        match self {
            Some(x) => x,
            None => other,
        }
    }

    pub fn or_else<F: fn() -> T>(self, other: F) -> T {
        match self {
            Some(x) => x,
            None => other(),
        }
    }

    pub fn or_default(self) -> T {
        match self {
            Some(x) => x,
            None => T::default(),
        }
    }

    pub fn map<U, F: fn(T) -> U>(self, f: F) -> Option<U> {
        match self {
            Some(x) => Some(f(x)),
            None => None,
        }
    }

    pub fn and_then<U, F: fn(T) -> Option<U>>(self, f: F) -> Option<U> {
        match self {
            Some(x) => f(x),
            None => None,
        }
    }

    pub fn filter<F: fn(&T) -> bool>(self, keep: F) -> Option<T> {
        match self {
            Some(x) => {
                if keep(&x) {
                    Some(x)
                } else {
                    None
                }
            },
            None => None,
        }
    }

    pub const fn as_ref(&self) -> Option<&T> {
        match self {
            Some(x) => Some(x),
            None => None,
        }
    }

    pub const fn as_mut(&mut self) -> Option<&mut T> {
        match self {
            Some(x) => Some(x),
            None => None,
        }
    }

    // Takes the value out, and leaves none behind.
    pub const fn take(&mut self) -> Option<T> {
        replace(self, None)
    }

    // Puts a value in, and returns what was there.
    pub const fn replace(&mut self, x: T) -> Option<T> {
        replace(self, Some(x))
    }

    pub const fn ok_or<E>(self, wrong: E) -> Result<T, E> {
        match self {
            Some(x) => Ok(x),
            None => Err(wrong),
        }
    }
}

impl Default for Option<T> {
    const fn default() -> Self {
        None
    }
}
