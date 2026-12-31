// A value with several owners in one thread.

use core::{fmt::Write, ptr};

struct Shared<T> {
    owners: usize,
    value: T,
}

pub struct Rc<T> {
    at: *mut Shared<T>,
}

impl Rc<T> {
    pub fn new(value: T) -> Self {
        let at = heap::get::<Shared<T>>(1);

        #[unsafe(mem)]
        at.write(Shared { owners: 1, value });

        Self { at }
    }

    // The value to change, if it has no other owner.
    pub fn get_mut(&mut self) -> Option<&mut T> {
        if self.owners() != 1 {
            return None;
        }

        #[unsafe(mem)]
        Some(&mut (*self.at).value)
    }

    pub fn owners(&self) -> usize {
        #[unsafe(mem)]
        (*self.at).owners
    }

    // Whether both own the same value, and not only equal ones.
    pub fn is_same(&self, other: &Self) -> bool {
        self.at as usize == other.at as usize
    }
}

impl Deref for Rc<T> {
    fn deref(&self) -> &T {
        #[unsafe(mem)]
        &(*self.at).value
    }
}

// One more owner of the same value.
impl Clone for Rc<T> {
    fn clone(&self) -> Self {
        #[unsafe(mem)]
        {
            (*self.at).owners += 1;
        }

        Self { at: self.at }
    }
}

impl Drop for Rc<T> {
    fn drop(&mut self) {
        #[unsafe(mem)]
        {
            (*self.at).owners -= 1;

            if (*self.at).owners == 0 {
                ptr::drop_all(self.at, 1);
                heap::give(self.at, 1);
            }
        }
    }
}

impl Equal for Rc<T> {
    fn equal(&self, other: &Self) -> bool {
        **self == **other
    }
}

impl Order for Rc<T> {
    fn order(&self, other: &Self) -> Ordering {
        **self <=> **other
    }
}

impl Hash for Rc<T> {
    fn hash(&self, seed: u64) -> u64 {
        (**self).hash(seed)
    }
}

impl Debug for Rc<T> {
    fn debug<W: Write>(&self, to: &mut W) {
        (**self).debug(to);
    }
}
