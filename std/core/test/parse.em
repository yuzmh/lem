#[test]
fn integers() {
    same!("42".parse::<u8>(), Some(42));
    same!("+7".parse::<u8>(), Some(7));
    same!("-128".parse::<i8>(), Some(-128));
    same!("127".parse::<i8>(), Some(127));
    same!("18446744073709551615".parse::<u64>(), Some(18446744073709551615));
    same!("340282366920938463463374607431768211455".parse::<u128>(), Some(u128::max_value()));
}

#[test]
fn integers_that_are_none() {
    let all = ["", "-", "+", "12a", " 1", "1 ", "-1", "256", "0x10"];

    for x in &all {
        same!(x.parse::<u8>(), None);
    }

    same!("-129".parse::<i8>(), None);
    same!("128".parse::<i8>(), None);
}

#[test]
fn other_bases() {
    same!(u32::parse_base("ff", 16), Some(255));
    same!(u32::parse_base("FF", 16), Some(255));
    same!(i32::parse_base("-101", 2), Some(-5));
    same!(u32::parse_base("z", 36), Some(35));
    same!(u32::parse_base("8", 8), None);
}

#[test]
fn booleans() {
    same!("true".parse::<bool>(), Some(true));
    same!("false".parse::<bool>(), Some(false));
    same!("True".parse::<bool>(), None);
}
