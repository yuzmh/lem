use alloc::{Bump, Vec};

#[global]
static MEMORY: Bump<4096> = Bump::new();

fn main() -> i32 {
    let mut v = Vec::<u8>::new();

    v.push(1);
    (4096 - MEMORY.left()) as i32
}
