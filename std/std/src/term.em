// The terminal: whether there is one, its size and its colors. The files are 0 for the input, 1
// for the output and 2 for errors.

use alloc::Str;
use sys::host::term as host;

extern "C" {
    fn getenv(name: *const u8) -> *const u8;
}

// Whether a person may sit at the other end, and not a file or a pipe.
pub fn tty(file: u32) -> bool {
    host::tty(file)
}

// The columns and rows of the terminal of the output, or `None` if that is none.
pub fn size() -> Option<(usize, usize)> {
    host::size(1)
}

#[derive(Copy, Equal)]
pub enum Style {
    Bold,
    Dim,
    Underline,
    Red,
    Green,
    Yellow,
    Blue,
    Magenta,
    Cyan,
}

// `text` in the color or the style `how`, to print it to the output. It stays as it is if the
// output is no terminal, or if the environment has a `NO_COLOR` that is not empty.
pub fn color(text: &str, how: Style) -> Str {
    let code = match how {
        Style::Bold => "1",
        Style::Dim => "2",
        Style::Underline => "4",
        Style::Red => "31",
        Style::Green => "32",
        Style::Yellow => "33",
        Style::Blue => "34",
        Style::Magenta => "35",
        Style::Cyan => "36",
    };

    #[unsafe(mem, ffi)]
    let plain = {
        let no = getenv("NO_COLOR\0" as *const u8);

        no as usize != 0 && *no != 0
    };

    if plain || !host::ansi(1) {
        return Str::from(text);
    }

    let mut all = Str::with(text.len() + 10);

    all += "\x1b[";
    all += code;
    all += "m";
    all += text;
    all += "\x1b[0m";
    all
}
