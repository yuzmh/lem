// The output.

#![when(os == "wasi")]

extern "C" {
    fn fwrite(from: *const u8, size: usize, n: usize, file: *mut u8) -> usize;

    static stdout: *mut u8;
    static stderr: *mut u8;
}

// Sends what was printed. 1 is the output, and 2 is that for errors.
#[inline]
pub fn send(file: u32, text: &[u8]) {
    #[unsafe(ffi)]
    fwrite(text as *const u8, 1, text.len(), if file == 1 { stdout } else { stderr });
}
