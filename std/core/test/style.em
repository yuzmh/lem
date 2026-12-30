use core::fmt::Buffer;

fn shows<T: Debug>(x: T, want: &str) -> bool {
    let mut to = Buffer::<512>::new();

    x.debug(&mut to);

    if to.text() != want {
        println!("got ", to.text(), " for ", want);
    }

    to.text() == want
}

#[test]
fn other_bases() {
    assert!(shows(255u8.hex(), "ff"));
    assert!(shows(8u32.octal(), "10"));
    assert!(shows(5i32.binary(), "101"));
    assert!(shows((-255).hex(), "-ff"));
    assert!(shows(35u8.base(36), "z"));
    assert!(shows(0u8.hex(), "0"));
}

#[test]
fn fields_of_a_width() {
    assert!(shows(style::right(42, 5), "   42"));
    assert!(shows(style::left(42, 5), "42   "));
    assert!(shows(style::middle(42, 5), " 42  "));
    assert!(shows(style::right("text", 2), "text"));
    assert!(shows(style::zeros(42, 5), "00042"));
    assert!(shows(style::zeros(-42, 5), "-0042"));
    assert!(shows(style::zeros(255u8.hex(), 4), "00ff"));
    assert!(shows(style::right(Some(1), 8), " Some(1)"));
}

#[test]
fn fixed_digits() {
    assert!(shows(3.14159.fixed(2), "3.14"));
    assert!(shows((-1.0).fixed(3), "-1.000"));
    assert!(shows(0.0.fixed(0), "0"));
    assert!(shows(99.999.fixed(2), "100.00"));
    assert!(shows(1e21.fixed(1), "1000000000000000000000.0"));
    assert!(shows(0.1.fixed(20), "0.10000000000000000555"));
}

#[test]
fn fixed_digits_round_halves_to_even() {
    assert!(shows(0.5.fixed(0), "0"));
    assert!(shows(1.5.fixed(0), "2"));
    assert!(shows(2.5.fixed(0), "2"));
    assert!(shows(0.125.fixed(2), "0.12"));
    assert!(shows(0.375.fixed(2), "0.38"));
}

#[test]
fn fixed_digits_of_special_values() {
    assert!(shows(f64::infinity().fixed(2), "inf"));
    assert!(shows(f64::nan().fixed(2), "nan"));
    assert!(shows((-0.0).fixed(1), "-0.0"));
}

extern "C" {
    fn snprintf(to: *mut u8, size: usize, format: *const u8, ...) -> i32;
}

fn spread(i: u64) -> u64 {
    let x = i *% 0x9e3779b97f4a7c15;

    (x ^ x >> 29) *% 0xbf58476d1ce4e5b9
}

#[test]
fn fixed_digits_agree_with_c() {
    for i in 0..5000u64 {
        // Numbers of all sizes, most of them near 1.
        let raw = spread(i);
        let exponent = if i % 4 == 0 {
            raw >> 52 & 0x7fe
        } else {
            1023 - 30 + (raw >> 52) % 80
        };
        let x = bits::<f64>(raw & 0x800fffffffffffff | exponent << 52);
        let places = (i % 25) as u32;
        let mut text = [0u8; 512];

        let n = #[unsafe(ffi)]
        snprintf(
            &mut text as *mut u8,
            512,
            "%.*f\0".bytes() as *const u8,
            places as i32,
            x,
        );

        let text = text;

        assert!(shows(
            x.fixed(places),
            utf8::check(&text[0..n as usize]).get()
        ));
    }
}
