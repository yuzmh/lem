// A value with several owners in several threads. Who only needs it for as long as the threads
// of `thread::both` or `each` can borrow it instead, which costs nothing.

use heap::inside;

struct Shared<T> {
    owners: Atomic<usize>,
    value: T,
}

pub struct Arc<T> {
    at: *mut Shared<T>,
}

// The owners see the value through `&` only, so it is enough that threads can have the value.
#[unsafe(mem)]
impl Send for Arc<T> {}

impl Arc<T> {
    pub fn new(value: T) -> Self {
        let at = heap::get::<Shared<T>>(1);

        #[unsafe(mem)]
        at.write(Shared { owners: Atomic::new(1), value });

        Self { at }
    }

    // The value to change, if it has no other owner.
    pub fn get_mut(&mut self) -> Option<&mut T> {
        #[unsafe(mem)]
        {
            if (*self.at).owners.load(Acquire) != 1 {
                return None;
            }

            Some(&mut (*self.at).value)
        }
    }

    pub fn owners(&self) -> usize {
        #[unsafe(mem)]
        (*self.at).owners.load(Relaxed)
    }

    // Whether both own the same value, and not only equal ones.
    pub fn same(&self, other: &Self) -> bool {
        self.at as usize == other.at as usize
    }
}

impl Deref for Arc<T> {
    fn deref(&self) -> &T {
        #[unsafe(mem)]
        &(*self.at).value
    }
}

// One more owner of the same value.
impl Clone for Arc<T> {
    fn clone(&self) -> Self {
        #[unsafe(mem)]
        (*self.at).owners.add(1, Relaxed);

        Self { at: self.at }
    }
}

impl Drop for Arc<T> {
    fn drop(&mut self) {
        #[unsafe(mem)]
        if (*self.at).owners.sub(1, Release) == 1 {
            // All that the others did with the value comes before its end.
            __fence(1);
            __drop(&mut (*self.at).value as *mut T);
            heap::give(self.at, 1);
        }
    }
}

inside!(Arc<T>, T);
