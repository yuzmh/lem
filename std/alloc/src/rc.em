// A value with several owners in one thread, and references that do not keep it.

use core::ptr;
use heap::inside;

struct Shared<T> {
    owners: usize,
    // The `Weak`s, and one more while there is an owner.
    weaks: usize,
    value: T,
}

pub struct Rc<T> {
    at: *mut Shared<T>,
}

impl Rc<T> {
    pub fn new(value: T) -> Self {
        let at = heap::get::<Shared<T>>(1);

        #[unsafe(mem)]
        at.write(Shared { owners: 1, weaks: 1, value });

        Self { at }
    }

    // The value to change, if it has no other owner and no `Weak`.
    pub fn get_mut(&mut self) -> Option<&mut T> {
        #[unsafe(mem)]
        {
            if (*self.at).owners != 1 || (*self.at).weaks != 1 {
                return None;
            }

            Some(&mut (*self.at).value)
        }
    }

    pub fn owners(&self) -> usize {
        #[unsafe(mem)]
        (*self.at).owners
    }

    // Whether both own the same value, and not only equal ones.
    pub fn same(&self, other: &Self) -> bool {
        self.at as usize == other.at as usize
    }

    // A reference that does not keep the value, such as from a child to its parent.
    pub fn weak(&self) -> Weak<T> {
        #[unsafe(mem)]
        {
            (*self.at).weaks += 1;
        }

        Weak { at: self.at }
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
                __drop(&mut (*self.at).value as *mut T);
                release(self.at);
            }
        }
    }
}

// One `Weak` less, and the memory with the last one.
#[unsafe(mem)]
fn release<T>(at: *mut Shared<T>) {
    #[unsafe(mem)]
    {
        (*at).weaks -= 1;

        if (*at).weaks == 0 {
            heap::give(at, 1);
        }
    }
}

// What refers to the value of an `Rc` without owning it. Two values that refer to each other
// with `Rc`s would never end.
pub struct Weak<T> {
    // Null for one that refers to nothing.
    at: *mut Shared<T>,
}

impl Weak<T> {
    // One that refers to nothing, to be replaced later.
    pub const fn new() -> Self {
        Self { at: 0 as usize as *mut Shared<T> }
    }

    // An owner of the value, if it still has one.
    pub fn get(&self) -> Option<Rc<T>> {
        #[unsafe(mem)]
        {
            if self.at as usize == 0 || (*self.at).owners == 0 {
                return None;
            }

            (*self.at).owners += 1;
        }

        Some(Rc { at: self.at })
    }
}

impl Clone for Weak<T> {
    fn clone(&self) -> Self {
        #[unsafe(mem)]
        if self.at as usize != 0 {
            (*self.at).weaks += 1;
        }

        Self { at: self.at }
    }
}

impl Drop for Weak<T> {
    fn drop(&mut self) {
        #[unsafe(mem)]
        if self.at as usize != 0 {
            release(self.at);
        }
    }
}

inside!(Rc<T>, T);
