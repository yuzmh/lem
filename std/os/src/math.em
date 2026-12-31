// The functions for numbers of the library for C: each one for an `f64`, and one with an `f` for
// an `f32`. `std::math` has them for all floats, without `unsafe`.

extern "C" {
    pub fn sin(x: f64) -> f64;
    pub fn sinf(x: f32) -> f32;
    pub fn cos(x: f64) -> f64;
    pub fn cosf(x: f32) -> f32;
    pub fn tan(x: f64) -> f64;
    pub fn tanf(x: f32) -> f32;
    pub fn asin(x: f64) -> f64;
    pub fn asinf(x: f32) -> f32;
    pub fn acos(x: f64) -> f64;
    pub fn acosf(x: f32) -> f32;
    pub fn atan(x: f64) -> f64;
    pub fn atanf(x: f32) -> f32;
    pub fn sinh(x: f64) -> f64;
    pub fn sinhf(x: f32) -> f32;
    pub fn cosh(x: f64) -> f64;
    pub fn coshf(x: f32) -> f32;
    pub fn tanh(x: f64) -> f64;
    pub fn tanhf(x: f32) -> f32;
    pub fn exp(x: f64) -> f64;
    pub fn expf(x: f32) -> f32;
    pub fn exp2(x: f64) -> f64;
    pub fn exp2f(x: f32) -> f32;
    pub fn expm1(x: f64) -> f64;
    pub fn expm1f(x: f32) -> f32;
    pub fn log(x: f64) -> f64;
    pub fn logf(x: f32) -> f32;
    pub fn log2(x: f64) -> f64;
    pub fn log2f(x: f32) -> f32;
    pub fn log10(x: f64) -> f64;
    pub fn log10f(x: f32) -> f32;
    pub fn log1p(x: f64) -> f64;
    pub fn log1pf(x: f32) -> f32;
    pub fn cbrt(x: f64) -> f64;
    pub fn cbrtf(x: f32) -> f32;
    pub fn pow(x: f64, y: f64) -> f64;
    pub fn powf(x: f32, y: f32) -> f32;
    pub fn atan2(x: f64, y: f64) -> f64;
    pub fn atan2f(x: f32, y: f32) -> f32;
    pub fn hypot(x: f64, y: f64) -> f64;
    pub fn hypotf(x: f32, y: f32) -> f32;
}
