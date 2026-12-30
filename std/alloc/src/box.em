// One value in memory of its own.

use core::{fmt::Write, ptr};

pub struct Box<T> {
    at: *mut T,
}

impl Box<T> {
    pub fn new(x: T) -> Self {
        let at = heap::get::<T>(1);

        #[unsafe(mem)]
        at.write(x);

        Self { at }
    }

    // Takes the value out, and gives the memory back.
    pub fn into(self) -> T {
        let mut all = self;
        let at = replace(&mut all.at, ptr::null_mut::<T>());

        #[unsafe(mem)]
        {
            let x = at.read();

            heap::give(at, 1);
            x
        }
    }
}

impl Deref for Box<T> {
    fn deref(&self) -> &T {
        #[unsafe(mem)]
        &*self.at
    }
}

impl DerefMut for Box<T> {
    fn deref_mut(&mut self) -> &mut T {
        #[unsafe(mem)]
        &mut *self.at
    }
}

impl Drop for Box<T> {
    fn drop(&mut self) {
        // Nothing is left behind `into`.
        if ptr::is_null(self.at) {
            return;
        }

        #[unsafe(mem)]
        {
            ptr::drop_all(self.at, 1);
            heap::give(self.at, 1);
        }
    }
}

impl Clone for Box<T> {
    fn clone(&self) -> Self {
        Self::new((**self).clone())
    }
}

impl Default for Box<T> {
    fn default() -> Self {
        Self::new(T::default())
    }
}

impl Equal for Box<T> {
    fn equal(&self, other: &Self) -> bool {
        **self == **other
    }
}

impl Order for Box<T> {
    fn order(&self, other: &Self) -> Ordering {
        **self <=> **other
    }
}

impl Hash for Box<T> {
    fn hash(&self, seed: u64) -> u64 {
        (**self).hash(seed)
    }
}

impl Debug for Box<T> {
    fn debug<W: Write>(&self, to: &mut W) {
        (**self).debug(to);
    }
}
