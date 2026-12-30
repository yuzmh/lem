use alloc::{Heap, Vec};

#[global]
static MEMORY: Heap<4096> = Heap::new();

fn main() -> i32 {
    let mut v = Vec::<u8>::new();

    v.push(1);

    // A block of 16 bytes, and what is skipped before it.
    let used = 4096 - MEMORY.left();

    if used >= 16 && used < 32 {
        4
    } else {
        0
    }
}
