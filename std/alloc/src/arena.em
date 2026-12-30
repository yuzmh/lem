// Many values that end together. Each costs a few instructions, and all go back at once.

use core::{mem::align_up, ptr};
use heap::{nowhere, GLOBAL};

// The first chunk is this large, and each next one twice as large as the one before.
const FIRST: usize = 4096;

struct Chunk {
    before: *mut Chunk,
    size: usize,
}

// The allocator is kept as its address and what calls it. A reference in a field would let the
// compiler think that a value in the arena may borrow the arena itself.
struct State {
    next: usize,
    end: usize,
    last: *mut Chunk,
    by: *const u8,
    get: fn(*const u8, usize) -> *mut u8,
    give: fn(*const u8, *mut u8, usize),
}

pub struct Arena {
    state: *mut State,
}

// `alloc` and `free` of the allocator at `by`, for memory with the alignment of a chunk.
fn get_from<A: Alloc>(by: *const u8, size: usize) -> *mut u8 {
    #[unsafe(mem)]
    let by = &*(by as *const A);

    by.alloc(size, align_of::<Chunk>())
}

fn give_to<A: Alloc>(by: *const u8, at: *mut u8, size: usize) {
    #[unsafe(mem)]
    let by = &*(by as *const A);

    by.free(at, size, align_of::<Chunk>());
}

impl Arena {
    // An arena with the memory of the global allocator.
    pub fn new() -> Self {
        #[unsafe(mem)]
        Self::with(&GLOBAL)
    }

    // An arena with the memory of `by`, which the caller keeps alive for as long as the arena.
    #[unsafe(mem)]
    pub fn with<A: Alloc>(by: &A) -> Self {
        let state = by.alloc(size_of::<State>(), align_of::<State>()) as *mut State;

        if ptr::is_null(state) {
            panic!();
        }

        // Past the end, so that the first value asks for a chunk.
        #[unsafe(mem)]
        state.write(State {
            next: 1,
            end: 0,
            last: ptr::null_mut::<Chunk>(),
            by: by as *const A as *const u8,
            get: get_from::<A>,
            give: give_to::<A>,
        });

        Self { state }
    }

    // Puts a value into the arena. Its `drop` never runs.
    #[inline]
    pub fn put<T>(&self, x: T) -> &mut T {
        #[unsafe(mem)]
        {
            let at = self.room::<T>(1);

            at.write(x);
            &mut *at
        }
    }

    // Copies a slice into the arena.
    pub fn copy<T: Copy>(&self, all: &[T]) -> &mut [T] {
        #[unsafe(mem)]
        {
            let at = self.room::<T>(all.len());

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

    // Ends all values. The newest chunk, which is the largest, stays for the next ones.
    pub fn reset(&mut self) {
        #[unsafe(mem)]
        {
            let s = &mut *self.state;

            if ptr::is_null(s.last) {
                return;
            }

            let before = (*s.last).before;

            release(s, before);
            (*s.last).before = ptr::null_mut::<Chunk>();
            s.next = s.last as usize + size_of::<Chunk>();
        }
    }

    // Memory for `n` values of `T`.
    #[inline]
    fn room<T>(&self, n: usize) -> *mut T {
        let (size, over) = n.overflowing_mul(size_of::<T>());

        if size == 0 && !over {
            return nowhere::<T>();
        }

        #[unsafe(mem)]
        {
            let s = &mut *self.state;
            let at = align_up(s.next, align_of::<T>());

            if over || at > s.end || size > s.end - at {
                return more(s, size, align_of::<T>(), over) as *mut T;
            }

            s.next = at + size;
            at as *mut T
        }
    }
}

// Takes `size` bytes from a new chunk.
#[cold]
#[noinline]
fn more(s: &mut State, size: usize, align: usize, over: bool) -> *mut u8 {
    if over || size > usize::max_value() / 4 {
        panic!();
    }

    #[unsafe(mem)]
    {
        let before = if ptr::is_null(s.last) {
            FIRST / 2
        } else {
            (*s.last).size
        };
        let all = (before * 2).max(size + align + size_of::<Chunk>());
        let get = s.get;
        let chunk = get(s.by, all) as *mut Chunk;

        if ptr::is_null(chunk) {
            panic!();
        }

        chunk.write(Chunk {
            before: s.last,
            size: all,
        });

        let at = align_up(chunk as usize + size_of::<Chunk>(), align);

        s.last = chunk;
        s.end = chunk as usize + all;
        s.next = at + size;
        at as *mut u8
    }
}

// Gives back the chunk at `last`, and all before it.
#[unsafe(mem)]
fn release(s: &State, last: *mut Chunk) {
    let give = s.give;
    let mut at = last;

    #[unsafe(mem)]
    while !ptr::is_null(at) {
        let Chunk { before, size } = at.read();

        give(s.by, at as *mut u8, size);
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
            let s = &*self.state;
            let give = s.give;
            let by = s.by;

            release(s, s.last);
            // The state lies in memory of the same allocator, which needs no more than the
            // alignment of a chunk.
            give(by, self.state as *mut u8, size_of::<State>());
        }
    }
}
