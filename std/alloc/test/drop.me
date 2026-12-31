// A value that counts how often one of its kind ends.

#[derive(Equal)]
pub struct Counted {
    pub ended: *mut u32,
    pub id: u32,
}

impl Drop for Counted {
    fn drop(&mut self) {
        #[unsafe(mem)]
        {
            *self.ended += 1;
        }
    }
}

pub fn counted(ended: *mut u32, id: u32) -> Counted {
    Counted { ended, id }
}
