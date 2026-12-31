// The terminal.

#![when(os == "wasi")]

extern "C" {
    fn isatty(file: i32) -> i32;
}

pub fn tty(file: u32) -> bool {
    #[unsafe(ffi)]
    isatty(file as i32) != 0
}

// The system does not tell.
pub fn size(file: u32) -> Option<(usize, usize)> {
    None
}

pub fn ansi(file: u32) -> bool {
    tty(file)
}
