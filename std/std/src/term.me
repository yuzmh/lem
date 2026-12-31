// The terminal: whether there is one, its size, colors and the cursor. The files are 0 for the
// input, 1 for the output and 2 for errors.

use alloc::Str;
use os::{env, term as native};

// Whether a person may sit at the other end, and not a file or a pipe.
pub fn tty(file: u32) -> bool {
    native::tty(file)
}

// The columns and rows of the terminal of the output, or `None` if that is none.
pub fn size() -> Option<(usize, usize)> {
    native::size(1)
}

#[derive(Copy, Equal)]
pub enum Style {
    Bold,
    Dim,
    Italic,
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
pub fn style(text: &str, how: Style) -> Str {
    let code = match how {
        Style::Bold => "1",
        Style::Dim => "2",
        Style::Italic => "3",
        Style::Underline => "4",
        Style::Red => "31",
        Style::Green => "32",
        Style::Yellow => "33",
        Style::Blue => "34",
        Style::Magenta => "35",
        Style::Cyan => "36",
    };

    if env::marked("NO_COLOR") || !native::ansi(1) {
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

// The codes for the screen are only written to a terminal that knows them, so a file or a pipe
// gets none.
fn code(all: &str) {
    if native::ansi(1) {
        print!(all);
    }
}

// Empties the screen, and puts the cursor at its top left.
pub fn clear() {
    code("\x1b[2J\x1b[H");
}

// Empties the line of the cursor, and puts the cursor at its start.
pub fn clear_line() {
    code("\x1b[2K\r");
}

// Puts the cursor at a column and a row of the screen, both from 0.
pub fn cursor(column: usize, row: usize) {
    if native::ansi(1) {
        print!("\x1b[", row + 1, ";", column + 1, "H");
    }
}

// Shows or hides the cursor. Show it again before the program ends.
pub fn show_cursor(shown: bool) {
    code(if shown { "\x1b[?25h" } else { "\x1b[?25l" });
}
