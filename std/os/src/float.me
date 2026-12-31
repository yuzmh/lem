// Floats and texts, where the library for C does it.

#![when(libc)]

use core::ptr;

extern "C" {
    #[name("snprintf")]
    fn print(to: *mut u8, size: usize, format: *const u8, ...) -> i32;
    fn strtod(from: *const u8, end: *mut *mut u8) -> f64;
    fn strtof(from: *const u8, end: *mut *mut u8) -> f32;
}

// Writes `x` with `digits` digits behind the point, as C does it in its locale, and returns how
// many bytes. `to` has to have room for all of them.
#[pre(to.len() >= 384 && digits >= 0 && digits <= 60)]
pub fn fixed(to: &mut [u8], x: f64, digits: i32) -> usize {
    #[unsafe(ffi)]
    print(to as *mut u8, to.len(), "%.*f\0" as *const u8, digits, x) as usize
}

// The closest float to the number that `text` has up to its first zero, which has to be there.
#[unsafe(mem)]
pub fn double(text: &[u8]) -> f64 {
    #[unsafe(ffi)]
    strtod(text as *const u8, ptr::null_mut::<*mut u8>())
}

#[unsafe(mem)]
pub fn single(text: &[u8]) -> f32 {
    #[unsafe(ffi)]
    strtof(text as *const u8, ptr::null_mut::<*mut u8>())
}
