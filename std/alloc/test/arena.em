use alloc::Arena;

struct Node {
    value: u32,
    next: Option<&Node>,
}

#[test]
fn values_that_point_to_one_another() {
    let all = Arena::new();
    let mut first: Option<&Node> = None;

    for value in 0..10_000 {
        first = Some(all.put(Node { value, next: first }));
    }

    let mut sum = 0;

    while let Some(n) = first {
        sum += n.value;
        first = n.next;
    }

    same!(sum, 49_995_000);
}

#[test]
fn slices_and_large_values() {
    let mut all = Arena::new();

    for _ in 0..3 {
        let big = all.put([7u8; 100_000]);
        let some = all.copy(&[1u16, 2, 3]);

        some[1] = 9;
        same!(*some, [1, 9, 3]);
        same!(big[99_999], 7);
        same!(all.text("lime"), "lime");
        all.reset();
    }
}
