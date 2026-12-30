// Counts how many values have ended.

pub struct Counted {
    to: *mut u32,
}

impl Counted {
    pub fn new(to: &mut u32) -> Counted {
        Counted { to: to as *mut u32 }
    }
}

impl Drop for Counted {
    fn drop(&mut self) {
        #[unsafe(mem)] {
            *self.to += 1;
        }
    }
}
