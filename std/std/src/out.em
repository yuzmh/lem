// Printing, and what is typed. The terminal and pipes are the output, and errors have their own.

use alloc::{Str, Vec};
use core::fmt::Write;
use os::io;

pub use os::io::flush;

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
        io::send(self.file, text.bytes());
    }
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

// The next line of the input without its end, or `None` behind the last one. What was printed is
// sent first, so that a question is there before the answer. The library for C keeps what comes
// behind the line for the next call.
pub fn input() -> Result<Option<Str>, Error> {
    let mut line = Vec::new();

    flush();

    loop {
        let c = io::getchar();

        if c < 0 && line.empty() {
            return Ok(None);
        }

        if c < 0 || c == 10 {
            break;
        }

        line.push(c as u8);
    }

    if line.last() == Some(&'\r') {
        line.pop();
    }

    match Str::check(line) {
        Some(text) => Ok(Some(text)),
        None => Err(Error::INVALID),
    }
}
