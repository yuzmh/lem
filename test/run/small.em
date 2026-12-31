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
