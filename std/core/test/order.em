#[test]
fn smaller_and_larger() {
    same!(order::min("b", "a"), "a");
    same!(order::max("b", "a"), "b");
    same!(order::clamp("d", "a", "c"), "c");
    same!(order::clamp("b", "a", "c"), "b");
}

#[test]
fn equal_values_keep_their_places() {
    let a = (1u32, 0u32);

    same!(order::min(a, a), a);
    same!(order::max(a, a), a);
}

#[test]
fn turning_an_order_around() {
    same!((1 <=> 2).reverse(), Ordering::Greater);
    same!((1 <=> 1).then(1 <=> 2), Ordering::Less);
    same!((2 <=> 1).then(1 <=> 2), Ordering::Greater);
}
