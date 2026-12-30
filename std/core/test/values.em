// `core` seen from outside.

#[test]
fn options() {
    assert!(Some(3).get() == 3 && Option::<i32>::None.or(4) == 4);
    assert!(Some(1) < Some(2) && Some("a") == Some("a"));
}

#[test]
fn hashes() { assert!((1u8).hash(0) != (2u8).hash(0) && "ab".hash(1) == "ab".hash(1)); }
