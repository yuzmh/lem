// One value in memory of its own. A `Box<T>` can become a `Box<dyn Trait>`.

use core::ptr;
use heap::inside;

#[dyn]
pub struct Box<T> {
    at: *mut T,
}

// Its memory belongs to nobody else, and changes only through `&mut`.
#[unsafe(mem)]
impl Send for Box<T> {}

impl Box<T> {
    pub fn new(x: T) -> Self {
        let at = heap::get::<T>(1);

        #[unsafe(mem)]
        at.write(x);

        Self { at }
    }

    // The address of the value, which the box gives up: `own` takes it back.
    pub fn leak(self) -> *mut T {
        let mut all = self;
        let at = all.at;

        all.at = ptr::null_mut::<T>();
        at
    }

    // A box again of what `leak` returned, which only happens once.
    #[unsafe(mem)]
    pub fn own(at: *mut T) -> Self {
        Self { at }
    }

    // Takes the value out, and gives the memory back.
    pub fn into(self) -> T {
        let at = self.leak();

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
        let at = self.at as *mut u8;

        if at as usize == 0 {
            return;
        }

        #[unsafe(mem)]
        {
            let size = __size_val(&*self.at);
            let align = __align_val(&*self.at);

            __drop(self.at);
            heap::give_bytes(at, size, align);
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

inside!(Box<T>, T);
