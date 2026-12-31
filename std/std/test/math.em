use std::math::{asin, atan2, cbrt, cos, exp, exp_m1, hypot, ln, ln_1p, log10, log2, pow, sin, tan};

fn close(x: f64, want: f64) -> bool {
    (x - want).abs() <= 1e-12 * want.abs().max(1.0)
}

#[test]
fn doubles() {
    let half = f64::PI / 2.0;

    assert!(close(sin(half), 1.0) && close(cos(half), 0.0) && close(tan(half / 2.0), 1.0));
    assert!(close(asin(1.0), half) && close(atan2(1.0, -1.0), 1.5 * half));
    assert!(close(exp(1.0), f64::E) && close(ln(f64::E), 1.0) && close(log2(8.0), 3.0));
    assert!(close(log10(1000.0), 3.0) && close(cbrt(27.0), 3.0));
    assert!(close(pow(2.0, 0.5), f64::SQRT2) && close(hypot(3.0, 4.0), 5.0));
    assert!(close(ln_1p(1e-20) * 1e20, 1.0) && close(exp_m1(1e-20) * 1e20, 1.0));
}

#[test]
fn singles() {
    assert!(pow(2.0f32, 10.0) == 1024.0 && (cos(f32::PI) + 1.0).abs() < 0.001);
}
