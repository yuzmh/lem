// Tuples and arrays can do what their parts can.

#[derive(Default, Equal, Order, Hash, Clone, Debug)]
struct All { list: [u32; 3], pair: (u8, bool), text: Option<&str> }

#[test]
fn tuples() {
    let a = (1u32, true, 'x');
    let b = a.clone();

    assert!(a == b && a <= b && (1u8, 2u8) < (1u8, 3u8) && (2u8, 0u8) > (1u8, 3u8));
    assert!((1u8, "a").hash(0) == (1u8, "a").hash(0) && (1u8, 2u8).hash(0) != (2u8, 1u8).hash(0));
    assert!((1u8, (2u8, 3u8)) == (1u8, (2u8, 3u8)) && (5u8,) != (6u8,));
}

#[test]
fn arrays() {
    assert!([1u8, 2] == [1u8, 2] && [1u8, 2] < [1u8, 3]);

    let x = All::default();
    let y = All { list: [0, 0, 1], pair: (0, false), text: Some("a") };

    assert!(x == x.clone() && x < y && x.list == [0; 3] && x.pair == (0, false));
}
