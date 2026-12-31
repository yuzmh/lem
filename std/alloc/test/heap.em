use alloc::{Alloc, Heap};
use core::{hash::mix, ptr};

static SMALL: Heap<256> = Heap::new();

#[test]
fn blocks_of_a_static() {
    let a = SMALL.alloc(3, 1);
    let b = SMALL.alloc(8, 8);

    assert!(a as usize != 0 && b as usize != 0 && a != b);
    same!(b as usize % 8, 0);
    SMALL.free(b, 8, 8);
    same!(SMALL.alloc(8, 8) as usize, b as usize);
    assert!(SMALL.alloc(300, 1) as usize == 0);
    assert!(SMALL.alloc(1, 8192) as usize == 0);
}

static HALVED: Heap<4096> = Heap::new();

#[test]
fn a_large_block_is_halved() {
    let a = HALVED.alloc(1024, 8);

    HALVED.free(a, 1024, 8);

    let left = HALVED.left();

    // They come from what is free, so the region gives nothing new.
    for i in 0..8 {
        assert!(HALVED.alloc(100, 8) as usize != 0);
    }

    same!(HALVED.left(), left);
}

static GROWING: Heap<4096> = Heap::new();

#[test]
fn resizing_keeps_what_is_there() {
    let a = GROWING.alloc(10, 1);

    #[unsafe(mem)]
    for i in 0usize..10 {
        *a.at(i) = i as u8;
    }

    // The block of 16 bytes has room.
    same!(GROWING.resize(a, 10, 16, 1) as usize, a as usize);

    let b = GROWING.resize(a, 16, 500, 1);

    assert!(b as usize != 0 && b != a);

    #[unsafe(mem)]
    for i in 0usize..10 {
        same!(*b.at(i), i as u8);
    }

    assert!(GROWING.resize(b, 500, 100000, 1) as usize == 0);
    GROWING.free(b, 500, 1);
}

static RANDOM: Heap<1048576> = Heap::new();

// Many sizes and alignments in turns: each block keeps its bytes, so none overlaps another.
#[test]
fn many_blocks_do_not_overlap() {
    let mut at = [ptr::null_mut::<u8>(); 64];
    let mut size = [0usize; 64];
    let mut align = [1usize; 64];

    for turn in 0..20000u64 {
        let i = (mix(turn, 0) % 64) as usize;

        if at[i] as usize != 0 {
            #[unsafe(mem)]
            for k in 0..size[i] {
                same!(*at[i].at(k), i as u8);
            }

            RANDOM.free(at[i], size[i], align[i]);
        }

        size[i] = 1 + (mix(turn, 1) % 2000) as usize;
        align[i] = 1usize << ((mix(turn, 2) % 8) as u32);
        at[i] = RANDOM.alloc(size[i], align[i]);
        assert!(at[i] as usize != 0);
        same!(at[i] as usize % align[i], 0);

        #[unsafe(mem)]
        for k in 0..size[i] {
            *at[i].at(k) = i as u8;
        }
    }
}
