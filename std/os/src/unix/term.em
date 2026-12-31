// The terminal.

#![when(unix)]

extern "C" {
    fn isatty(file: i32) -> i32;
    fn ioctl(file: i32, what: usize, ...) -> i32;
}

// What asks a terminal for its size. Linux has other numbers than the BSDs, but not on all
// processors.
#[when((os == "linux" || os == "emscripten") && !(arch == "powerpc" || arch == "powerpcle"
    || arch == "powerpc64" || arch == "powerpc64le" || arch == "mips" || arch == "mipsel"
    || arch == "mips64" || arch == "mips64el" || arch == "sparc" || arch == "sparcel"
    || arch == "sparc64"))]
const WINDOW: usize = 0x5413;

#[when(apple || os == "freebsd" || os == "netbsd" || os == "openbsd" || os == "dragonfly"
    || os == "aix" || os == "linux" && (arch == "powerpc" || arch == "powerpcle"
    || arch == "powerpc64" || arch == "powerpc64le" || arch == "mips" || arch == "mipsel"
    || arch == "mips64" || arch == "mips64el" || arch == "sparc" || arch == "sparcel"
    || arch == "sparc64"))]
const WINDOW: usize = 0x40087468;

#[when(os == "solaris")]
const WINDOW: usize = 0x5468;

#[when(os == "haiku")]
const WINDOW: usize = 0x800c;

pub fn tty(file: u32) -> bool {
    #[unsafe(ffi)]
    isatty(file as i32) != 0
}

// The columns and rows of the terminal behind `file`.
#[when(!(os == "windows" || os == "wasi"))]
pub fn size(file: u32) -> Option<(usize, usize)> {
    // Rows, columns, and two sizes in dots.
    let mut all = [0u16; 4];

    #[unsafe(ffi)]
    if ioctl(file as i32, WINDOW, &mut all as *mut u16) != 0 || all[1] == 0 {
        return None;
    }

    Some((all[1] as usize, all[0] as usize))
}

// Whether `file` takes the codes of ANSI, such as for colors.
pub fn ansi(file: u32) -> bool {
    tty(file)
}
