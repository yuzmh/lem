// The output.

#![when(unix)]

// Sends what was printed. 1 is the output, and 2 is that for errors.
#[when(!(os == "netbsd" || os == "openbsd" || os == "solaris" || os == "aix"))]
extern "C" {
    fn fwrite(from: *const u8, size: usize, n: usize, file: *mut u8) -> usize;

    #[when(apple || os == "freebsd" || os == "dragonfly")]
    #[name("__stdoutp")]
    static stdout: *mut u8;

    #[when(apple || os == "freebsd" || os == "dragonfly")]
    #[name("__stderrp")]
    static stderr: *mut u8;

    #[when(!(apple || os == "freebsd" || os == "dragonfly"))]
    static stdout: *mut u8;

    #[when(!(apple || os == "freebsd" || os == "dragonfly"))]
    static stderr: *mut u8;
}

#[when(!(os == "netbsd" || os == "openbsd" || os == "solaris" || os == "aix"))]
#[inline]
pub fn send(file: u32, text: &[u8]) {
    #[unsafe(ffi)]
    fwrite(text as *const u8, 1, text.len(), if file == 1 { stdout } else { stderr });
}

// These only have macros of C for them.
#[when(os == "netbsd" || os == "openbsd" || os == "solaris" || os == "aix")]
pub fn send(file: u32, text: &[u8]) {
    let _ = file::write(file as i32, text);
}
