// A value that may have failed.

use derive::names;

#[bare]
#[try]
#[derive(Clone, Copy, Debug, Equal, Hash, Order)]
pub enum Result<T, E> {
    Ok(T),
    Err(E),
}

impl Result<T, E> {
    pub const fn is_ok(&self) -> bool {
        match *self {
            Ok(_) => true,
            Err(_) => false,
        }
    }

    pub const fn is_err(&self) -> bool {
        !self.is_ok()
    }

    // Returns the value, or ends the program if there is none.
    pub const fn get(self) -> T {
        match self {
            Ok(x) => x,
            Err(_) => panic!(),
        }
    }

    // The same, but says `why` and what was wrong first.
    #[when(libc)]
    pub fn expect(self, why: &str) -> T {
        match self {
            Ok(x) => x,
            Err(e) => {
                eprintln!(why, ": ", e);
                panic!()
            },
        }
    }

    // Returns what is wrong, or ends the program if nothing is.
    pub const fn get_err(self) -> E {
        match self {
            Ok(_) => panic!(),
            Err(e) => e,
        }
    }

    pub const fn or(self, other: T) -> T {
        match self {
            Ok(x) => x,
            Err(_) => other,
        }
    }

    pub fn or_else<F: fn(E) -> T>(self, other: F) -> T {
        match self {
            Ok(x) => x,
            Err(e) => other(e),
        }
    }

    pub fn or_default(self) -> T {
        match self {
            Ok(x) => x,
            Err(_) => T::default(),
        }
    }

    pub fn map<U, F: fn(T) -> U>(self, f: F) -> Result<U, E> {
        match self {
            Ok(x) => Ok(f(x)),
            Err(e) => Err(e),
        }
    }

    pub fn map_err<G, F: fn(E) -> G>(self, f: F) -> Result<T, G> {
        match self {
            Ok(x) => Ok(x),
            Err(e) => Err(f(e)),
        }
    }

    pub fn and_then<U, F: fn(T) -> Result<U, E>>(self, f: F) -> Result<U, E> {
        match self {
            Ok(x) => f(x),
            Err(e) => Err(e),
        }
    }

    pub const fn as_ref(&self) -> Result<&T, &E> {
        match self {
            Ok(x) => Ok(x),
            Err(e) => Err(e),
        }
    }

    pub const fn as_mut(&mut self) -> Result<&mut T, &mut E> {
        match self {
            Ok(x) => Ok(x),
            Err(e) => Err(e),
        }
    }

    pub const fn ok(self) -> Option<T> {
        match self {
            Ok(x) => Some(x),
            Err(_) => None,
        }
    }

    pub const fn err(self) -> Option<E> {
        match self {
            Ok(_) => None,
            Err(e) => Some(e),
        }
    }
}
