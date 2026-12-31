// The terminal, on a target with a library for C.

use core::{fmt::Write, ptr};

extern "C" {
    fn fflush(file: *mut u8) -> i32;
}

// Each system has its own names for the output and that for errors.
#[when(!(os == "netbsd" || os == "openbsd" || os == "solaris" || os == "aix"))]
extern "C" {
    fn fwrite(from: *const u8, size: usize, n: usize, file: *mut u8) -> usize;

    #[when(os == "windows")]
    fn __acrt_iob_func(file: u32) -> *mut u8;

    #[when(apple || os == "freebsd" || os == "dragonfly")]
    #[name("__stdoutp")]
    static stdout: *mut u8;

    #[when(apple || os == "freebsd" || os == "dragonfly")]
    #[name("__stderrp")]
    static stderr: *mut u8;

    #[when(!(apple || os == "windows" || os == "freebsd" || os == "dragonfly"))]
    static stdout: *mut u8;

    #[when(!(apple || os == "windows" || os == "freebsd" || os == "dragonfly"))]
    static stderr: *mut u8;
}

#[when(os == "windows")]
fn send(file: u32, text: &[u8]) {
    #[unsafe(ffi)]
    fwrite(text as *const u8, 1, text.len(), __acrt_iob_func(file));
}

#[when(!(os == "windows" || os == "netbsd" || os == "openbsd" || os == "solaris" || os == "aix"))]
#[inline]
fn send(file: u32, text: &[u8]) {
    #[unsafe(ffi)]
    fwrite(text as *const u8, 1, text.len(), if file == 1 { stdout } else { stderr });
}

// These only have macros of C for them.
#[when(os == "netbsd" || os == "openbsd" || os == "solaris" || os == "aix")]
extern "C" {
    fn write(file: u32, from: *const u8, size: usize) -> isize;
}

#[when(os == "netbsd" || os == "openbsd" || os == "solaris" || os == "aix")]
fn send(file: u32, text: &[u8]) {
    #[unsafe(ffi)]
    write(file, text as *const u8, text.len());
}

// A file of C: 1 is the output, which sends a line at a time to a terminal and larger parts
// elsewhere, and 2 is that for errors, which sends all at once.
pub struct Output {
    file: u32,
}

impl Output {
    #[inline]
    pub fn new(file: u32) -> Output {
        Output { file }
    }
}

impl Write for Output {
    #[inline]
    fn write(&mut self, text: &[u8]) {
        send(self.file, text);
    }
}

// Sends what the library for C still keeps, such as a question without an end of the line.
pub fn flush() {
    #[unsafe(ffi)]
    fflush(ptr::null_mut::<u8>());
}

// Returns the code that writes the text `x` to `to`, if there is one.
const fn put(x: Expr) -> Expr {
    if x.text().len() == 0 { quote { () } } else { quote { to.write($x.bytes()) } }
}

// Returns the code that writes all of `all` and then `end` to `file`. Texts that follow one
// another become one.
const fn written(file: Expr, end: Expr, all: &[Expr]) -> Expr {
    let mut body = quote { () };
    let mut said = text("");

    for i in 0..all.len() {
        let x = all[i];

        if x.istext() {
            said = text(said.text(), x.text());
        } else {
            let before = put(said);

            body = quote {
                {
                    $body;
                    $before;
                    $x.debug(&mut to);
                }
            };
            said = text("");
        }
    }

    let last = put(text(said.text(), end.text()));

    quote {
        {
            let mut to = $file;

            $body;
            $last;
        }
    }
}

// Write all arguments, one behind the other: to the output, or to that for errors, and with an
// end of the line or without.
pub macro print(all: [Expr]) -> Expr {
    written(quote { Output::new(1) }, quote { "" }, all)
}

pub macro println(all: [Expr]) -> Expr {
    written(quote { Output::new(1) }, quote { "\n" }, all)
}

pub macro eprint(all: [Expr]) -> Expr {
    written(quote { Output::new(2) }, quote { "" }, all)
}

pub macro eprintln(all: [Expr]) -> Expr {
    written(quote { Output::new(2) }, quote { "\n" }, all)
}
