// What the passes on MIR make smaller, and must not change.

// What a function further down does is known here, so nothing can fail.
#[no_panic]
fn earlier(x: u32) -> u32 {
    half(x) + 1
}

fn half(x: u32) -> u32 {
    x / 2
}

#[test]
fn small_functions_in_any_order() {
    assert!(earlier(9) == 5);
}

struct Pair {
    all: [i64; 3],
    more: [u8; 3],
}

// Of what the loop does to `x`, the last assignment is nothing.
#[inline(never)]
fn to_itself(n: usize) -> Pair {
    let mut x = 4u64;
    let mut i = 0usize;

    while i < n {
        i += 1;
        x = (x >> 1) % 7;

        if x > 31 {
            return Pair { all: [1, 2, 3], more: [1, 2, 3] };
        }

        x = x;
    }

    x = x;
    Pair { all: [x as i64, 5, 6], more: [4, 5, 6] }
}

#[test]
fn a_value_that_goes_to_itself() {
    let p = to_itself(1);

    assert!(p.all[0] == 2 && p.more[2] == 6);
}
