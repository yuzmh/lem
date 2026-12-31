// Many values that end together. Each costs a few instructions, and all go back at once.

use core::{mem::align_up, ptr};
use heap::{nowhere, GLOBAL};

// The first chunk is this large, and each next one twice as large as the one before. Addresses of
// 16 bits have little memory.
const FIRST: usize = if __size::<usize>() == 2 { 128 } else { 4096 };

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

    by.alloc(size, __align::<Chunk>())
}

fn give_to<A: Alloc>(by: *const u8, at: *mut u8, size: usize) {
    #[unsafe(mem)]
    let by = &*(by as *const A);

    by.free(at, size, __align::<Chunk>());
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
        let state = by.alloc(__size::<State>(), __align::<State>()) as *mut State;

        if state as usize == 0 {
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

            __copy(all as *const T, at, all.len());

            __slice_mut(at, all.len())
        }
    }

    pub fn text(&self, text: &str) -> &str {
        #[unsafe(mem)]
        __text(self.copy(text.bytes()))
    }

    // Ends all values. The newest chunk, which is the largest, stays for the next ones.
    pub fn reset(&mut self) {
        #[unsafe(mem)]
        {
            let s = &mut *self.state;

            if s.last as usize == 0 {
                return;
            }

            let before = (*s.last).before;

            release(s, before);
            (*s.last).before = ptr::null_mut::<Chunk>();
            s.next = s.last as usize + __size::<Chunk>();
        }
    }

    // Memory for `n` values of `T`.
    #[inline]
    fn room<T>(&self, n: usize) -> *mut T {
        let (size, over) = __mul_over(n, __size::<T>());

        if size == 0 && !over {
            return nowhere::<T>();
        }

        #[unsafe(mem)]
        {
            let s = &mut *self.state;
            let at = align_up(s.next, __align::<T>());

            if over || at > s.end || size > s.end - at {
                return more(s, size, __align::<T>(), over) as *mut T;
            }

            s.next = at + size;
            at as *mut T
        }
    }
}

// Takes `size` bytes from a new chunk.
#[cold]
#[inline(never)]
fn more(s: &mut State, size: usize, align: usize, over: bool) -> *mut u8 {
    if over || size > usize::MAX / 4 {
        panic!();
    }

    #[unsafe(mem)]
    {
        let before = if s.last as usize == 0 {
            FIRST / 2
        } else {
            (*s.last).size
        };
        let all = (before * 2).max(size + align + __size::<Chunk>());
        let get = s.get;
        let chunk = get(s.by, all) as *mut Chunk;

        if chunk as usize == 0 {
            panic!();
        }

        chunk.write(Chunk {
            before: s.last,
            size: all,
        });

        let at = align_up(chunk as usize + __size::<Chunk>(), align);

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
    while at as usize != 0 {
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
            give(by, self.state as *mut u8, __size::<State>());
        }
    }
}
