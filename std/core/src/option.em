// Values that may be missing, or have failed.

#[bare]
#[try]
#[gen]
#[derive(Copy, Clone, Equal, Order, Hash, Debug)]
pub enum Option<T> { Some(T), None }

impl Option<T> {
    pub const fn issome(&self) -> bool {
        match *self { Some(_) => true, None => false }
    }

    pub const fn isnone(&self) -> bool { !self.issome() }

    // Returns the value, or ends the program if there is none.
    pub const fn get(self) -> T {
        match self { Some(x) => x, None => panic!() }
    }

    pub const fn or(self, other: T) -> T {
        match self { Some(x) => x, None => other }
    }

    pub const fn asref(&self) -> Option<&T> {
        match self { Some(x) => Some(x), None => None }
    }

    // Takes the value out, and leaves none behind.
    pub const fn take(&mut self) -> Option<T> { swap(self, None) }

    pub const fn okor<E>(self, wrong: E) -> Result<T, E> {
        match self { Some(x) => Ok(x), None => Err(wrong) }
    }
}

#[bare]
#[try]
#[derive(Copy, Clone, Equal, Order, Hash, Debug)]
pub enum Result<T, E> { Ok(T), Err(E) }

impl Result<T, E> {
    pub const fn isok(&self) -> bool {
        match *self { Ok(_) => true, Err(_) => false }
    }

    pub const fn iserr(&self) -> bool { !self.isok() }

    // Returns the value, or ends the program if there is none.
    pub const fn get(self) -> T {
        match self { Ok(x) => x, Err(_) => panic!() }
    }

    pub const fn or(self, other: T) -> T {
        match self { Ok(x) => x, Err(_) => other }
    }

    pub const fn ok(self) -> Option<T> {
        match self { Ok(x) => Some(x), Err(_) => None }
    }

    pub const fn err(self) -> Option<E> {
        match self { Ok(_) => None, Err(x) => Some(x) }
    }
}
