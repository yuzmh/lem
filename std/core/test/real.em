#[test]
fn kinds_of_values() {
    assert!(f64::nan().isnan());
    assert!(f64::infinity().isinfinite());
    assert!(!f64::nan().isinfinite());
    assert!(1.0.isfinite());
    assert!(!f32::infinity().isfinite());
}

#[test]
fn constants_of_the_types() {
    same!(f64::maxvalue(), 1.7976931348623157e308);
    same!(f64::epsilon(), 2.220446049250313e-16);
    same!(f32::maxvalue(), 3.4028235e38f32);
    same!(f32::epsilon(), 1.1920929e-7f32);
}

#[test]
fn a_number_wins_over_nan() {
    same!(f64::nan().min(2.0), 2.0);
    same!(2.0.max(f64::nan()), 2.0);
    same!(1.0.min(2.0), 1.0);
    same!((-1.0).clamp(0.0, 1.0), 0.0);
}

#[test]
fn signs() {
    same!((-2.5).abs(), 2.5);
    same!(3.0f64.copysign(-0.0), -3.0);
    same!(bits::<u64>(0.0.copysign(-1.0)), 0x8000000000000000);
}

#[test]
fn rounding_goes_where_it_says() {
    same!((-2.5).trunc(), -2.0);
    same!((-2.5).floor(), -3.0);
    same!((-2.5).ceil(), -2.0);
    same!((-2.5).round(), -3.0);
    same!(2.5f32.round(), 3.0);
    same!(0.49999999999999994.round(), 0.0);
    same!((-0.75).fract(), -0.75);
}

#[test]
fn rounding_keeps_what_has_no_fraction() {
    same!(1e300.floor(), 1e300);
    same!(f64::infinity().ceil(), f64::infinity());
    assert!(f64::nan().trunc().isnan());
    same!(bits::<u64>((-0.5).ceil()), 0x8000000000000000);
    same!(bits::<u64>((-0.0).floor()), 0x8000000000000000);
}

#[test]
fn total_order_places_every_value() {
    let all = [
        -f64::nan(),
        -f64::infinity(),
        -1.0,
        -0.0,
        0.0,
        1.0,
        f64::infinity(),
        f64::nan(),
    ];

    for i in 1..all.len() {
        same!(all[i - 1].totalorder(&all[i]), Ordering::Less);
    }
}

extern "C" {
    #[name("sqrt")]
    fn libroot(x: f64) -> f64;
}

// Numbers with all kinds of exponents.
fn spread(i: u64) -> f64 {
    bits::<f64>(i *% 0x9e3779b97f4a7c15 >> 2)
}

#[test]
fn square_roots_are_the_closest_numbers() {
    for i in 0..3000u64 {
        let x = spread(i);

        if x.isfinite() {
            let want = #[unsafe(ffi)]
            libroot(x);

            same!(bits::<u64>(x.sqrt()), bits::<u64>(want));
            same!(bits::<u64>(real::softroot(x)), bits::<u64>(want));
        }
    }
}

#[test]
fn square_roots_of_special_values() {
    same!(4.0f32.sqrt(), 2.0);
    same!(real::softroot(0.0), 0.0);
    same!(real::softroot(f64::infinity()), f64::infinity());
    same!(real::softroot(4.9e-324), 2.2227587494850775e-162);
    assert!(real::softroot(-1.0).isnan());
    assert!((-1.0).sqrt().isnan());
}
