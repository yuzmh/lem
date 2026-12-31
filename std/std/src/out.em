// The terminal, on a target with a library for C.

use core::{fmt::Write, ptr};
use sys::host;

extern "C" {
    fn fflush(file: *mut u8) -> i32;
}

// A file of C: 1 is the output, which sends a line at a time to a terminal and larger parts
// elsewhere, and 2 is that for errors, which sends all at once.
pub struct Out {
    file: u32,
}

impl Out {
    #[inline]
    pub fn new(file: u32) -> Out {
        Out { file }
    }
}

impl Write for Out {
    #[inline]
    fn write(&mut self, text: &str) {
        host::send(self.file, text.bytes());
    }
}

// Sends what the library for C still keeps, such as a question without an end of the line.
pub fn flush() {
    #[unsafe(ffi)]
    fflush(ptr::null_mut::<u8>());
}

// Returns the code that writes the text `x` to `to`, if there is one.
const fn put(x: Expr) -> Expr {
    if x.text().len() == 0 { quote { () } } else { quote { to.write($x) } }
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
    written(quote { Out::new(1) }, quote { "" }, all)
}

pub macro println(all: [Expr]) -> Expr {
    written(quote { Out::new(1) }, quote { "\n" }, all)
}

pub macro eprint(all: [Expr]) -> Expr {
    written(quote { Out::new(2) }, quote { "" }, all)
}

pub macro eprintln(all: [Expr]) -> Expr {
    written(quote { Out::new(2) }, quote { "\n" }, all)
}
