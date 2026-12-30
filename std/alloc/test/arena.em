use alloc::{Arena, Heap};

struct Node {
    value: u32,
    next: Option<&Node>,
}

#[test]
fn values_point_to_one_another() {
    let all = Arena::new();
    let mut first: Option<&Node> = None;

    // Far past the first chunk.
    for value in 0..10000 {
        first = Some(all.put(Node { value, next: first }));
    }

    let mut sum = 0u64;

    while let Some(n) = first {
        sum += n.value as u64;
        first = n.next;
    }

    same!(sum, 49995000);
}

#[align(256)]
struct Wide {
    x: u8,
}

#[test]
fn kinds_of_values() {
    let all = Arena::new();
    let a = all.put(1u8);
    let b = all.put(2u64);
    let c = all.put(Wide { x: 3 });
    let d = all.copy(&[4u32, 5, 6]);
    let t = all.text("text");
    let big = all.copy(&[7u8; 10000]);
    all.put(());


    assert!(*a == 1 && *b == 2 && c.x == 3 && *d == [4, 5, 6] && t == "text");
    same!(c as *mut Wide as usize % 256, 0);
    same!(b as *mut u64 as usize % align_of::<u64>(), 0);
    same!(big[9999], 7);
    same!(all.copy(&[0u64; 0]).len(), 0);
}

#[test]
fn memory_is_used_again() {
    let mut all = Arena::new();

    for i in 0..1000 {
        all.put([0u8; 100]);
    }

    all.reset();

    let first = all.put(1u64) as *mut u64 as usize;

    all.reset();
    same!(all.put(1u64) as *mut u64 as usize, first);
    Arena::new().reset();
}

static MEMORY: Heap<16384> = Heap::new();

#[test]
fn memory_from_another_allocator() {
    {
        let all = #[unsafe(mem)] Arena::with(&MEMORY);

        for i in 0..100 {
            same!(*all.put(i), i);
        }

        assert!(MEMORY.left() < 16384);
    }
}

static TINY: Heap<64> = Heap::new();

#[test(panic)]
fn no_memory_left() {
    let all = #[unsafe(mem)] Arena::with(&TINY);

    all.put(1u8);
}
