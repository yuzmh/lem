// All widths of floats.
#![enable(f16, f128)]

fn half(x: f16) -> f16 { x / 2.0 }

#[test]
fn widths() {
    assert!(half(3.0) == 1.5);
    assert!((1.0f128 / 3.0) as f64 == 1.0 / 3.0);
    assert!(0.1f32 as f64 != 0.1);
    assert!(7.5 % 2.0 == 1.5);
    assert!(-(1.5) < 0.0);
}

#[when(arch == "x86_64" || arch == "x86")]
#[enable(f80)]
#[test]
fn widest() {
    assert!(1.0f80 / 3.0 != 0.333);
}

const THIRD: f128 = 1.0 / 3.0;

#[test]
fn constant() {
    let x: f128 = 3.0;

    assert!(THIRD == 1.0 / x);
}
