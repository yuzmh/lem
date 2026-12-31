// The output, the output for errors and the input of the program, by the library for C.

#[when(unix)]
pub use unix::io::send;

#[when(os == "windows")]
pub use windows::io::send;

#[when(os == "wasi")]
pub use wasi::io::send;

extern "C" {
    fn fflush(file: *mut u8) -> i32;
    #[name("getchar")]
    fn next() -> i32;
}

// Sends what the library for C still keeps of what was printed.
pub fn flush() {
    #[unsafe(ffi)]
    fflush(core::ptr::null_mut::<u8>());
}

// The next byte of the input, or a number below 0 at its end. The library keeps what comes behind.
#[inline]
pub fn getchar() -> i32 {
    #[unsafe(ffi)]
    next()
}
