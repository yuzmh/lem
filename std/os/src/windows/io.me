// The output.

#![when(os == "windows")]

extern "C" {
    fn fwrite(from: *const u8, size: usize, n: usize, file: *mut u8) -> usize;
    fn __acrt_iob_func(file: u32) -> *mut u8;
}

// Sends what was printed. 1 is the output, and 2 is that for errors.
pub fn send(file: u32, text: &[u8]) {
    #[unsafe(ffi)]
    fwrite(text as *const u8, 1, text.len(), __acrt_iob_func(file));
}
