// The terminal.

#![when(os == "windows")]

extern "C" {
    fn GetStdHandle(which: u32) -> usize;
    fn GetConsoleMode(file: usize, mode: *mut u32) -> i32;
    fn SetConsoleMode(file: usize, mode: u32) -> i32;
    fn GetConsoleScreenBufferInfo(file: usize, to: *mut i16) -> i32;
}

// The console of the input, the output or that for errors, and how it is set.
fn console(file: u32) -> Option<(usize, u32)> {
    if file > 2 {
        return None;
    }

    let mut mode = 0u32;

    #[unsafe(ffi)]
    {
        // The three are -10, -11 and -12.
        let handle = GetStdHandle(0xfffffff6 - file);

        if GetConsoleMode(handle, &mut mode as *mut u32) == 0 {
            return None;
        }

        Some((handle, mode))
    }
}

pub fn tty(file: u32) -> bool {
    console(file).some()
}

// The columns and rows of the window of the console behind `file`.
pub fn size(file: u32) -> Option<(usize, usize)> {
    let (handle, _) = console(file)?;
    // The size of what is kept, the cursor, the colors, the edges of the window from the left,
    // the top, the right and the bottom, and the largest size.
    let mut all = [0i16; 11];

    #[unsafe(ffi)]
    if GetConsoleScreenBufferInfo(handle, &mut all as *mut i16) == 0 {
        return None;
    }

    Some(((all[7] - all[5] + 1) as usize, (all[8] - all[6] + 1) as usize))
}

// Whether `file` takes the codes of ANSI, which a console of Windows only does once asked to.
pub fn ansi(file: u32) -> bool {
    match console(file) {
        // 1 is processed output, and 4 the codes of a virtual terminal.
        Some((handle, mode)) => #[unsafe(ffi)] SetConsoleMode(handle, mode | 5) != 0,
        None => false,
    }
}
