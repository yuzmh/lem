// Many values that end together. Each only costs a few instructions.

use core::{mem::alignup, ptr};

// The first block is this large, and each next one twice as large as the one before.
const FIRST: usize = 4096;

struct Block {
    before: *mut Block,
    size: usize,
}

struct State {
    next: usize,
    end: usize,
    last: *mut Block,
}

pub struct Arena {
    state: *mut State,
}

impl Arena {
    pub fn new() -> Self {
        let state = heap::get::<State>(1);

        #[unsafe(mem)]
        state.write(State {
            next: 0,
            end: 0,
            last: ptr::nullmut::<Block>(),
        });

        Self { state }
    }

    // Puts a value into the arena. Its `drop` does not run.
    #[inline]
    pub fn put<T>(&self, x: T) -> &mut T {
        #[unsafe(mem)]
        {
            let at = self.take(size_of::<T>(), align_of::<T>()) as *mut T;

            at.write(x);
            &mut *at
        }
    }

    // Copies a slice into the arena.
    pub fn copy<T: Copy>(&self, all: &[T]) -> &mut [T] {
        #[unsafe(mem)]
        {
            let at = self.take(all.len() * size_of::<T>(), align_of::<T>()) as *mut T;

            for i in 0..all.len() {
                at.at(i).write(all[i]);
            }

            slice_mut(at, all.len())
        }
    }

    pub fn text(&self, text: &str) -> &str {
        #[unsafe(mem)]
        text_of(self.copy(text.bytes()))
    }

    // Ends all values. The largest block stays for the next ones.
    pub fn reset(&mut self) {
        #[unsafe(mem)]
        {
            let s = &mut *self.state;

            if ptr::isnull(s.last) {
                return;
            }

            release((*s.last).before);
            (*s.last).before = ptr::nullmut::<Block>();
            s.next = s.last as usize + size_of::<Block>();
        }
    }

    #[inline]
    fn take(&self, size: usize, align: usize) -> *mut u8 {
        #[unsafe(mem)]
        {
            let s = &mut *self.state;
            let at = alignup(s.next, align);

            if at > s.end || size > s.end - at {
                return more(s, size, align);
            }

            s.next = at + size;
            at as *mut u8
        }
    }
}

// Takes `size` bytes from a new block.
#[cold]
#[noinline]
fn more(s: &mut State, size: usize, align: usize) -> *mut u8 {
    #[unsafe(mem)]
    {
        let before = if ptr::isnull(s.last) {
            FIRST / 2
        } else {
            (*s.last).size
        };
        let all = (before * 2).max(size + align + size_of::<Block>());
        let words = all.divceil(size_of::<Block>());
        let block = heap::get::<Block>(words);

        block.write(Block {
            before: s.last,
            size: words * size_of::<Block>(),
        });

        let at = alignup(block as usize + size_of::<Block>(), align);

        s.last = block;
        s.end = block as usize + (*block).size;
        s.next = at + size;
        at as *mut u8
    }
}

// Gives back the block at `last`, and all before it.
#[unsafe(mem)]
fn release(last: *mut Block) {
    let mut at = last;

    #[unsafe(mem)]
    while !ptr::isnull(at) {
        let Block { before, size } = at.read();

        heap::give(at, size / size_of::<Block>());
        at = before;
    }
}

impl Default for Arena {
    fn default() -> Self {
        Self::new()
    }
}

impl Drop for Arena {
    fn drop(&mut self) {
        #[unsafe(mem)]
        {
            release((*self.state).last);
            heap::give(self.state, 1);
        }
    }
}
