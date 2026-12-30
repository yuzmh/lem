// The output of a program.

extern "C" {
    #[name("write")]
    fn output(file: i32, from: *const u8, size: usize) -> isize;
}

// A file of the system, which gets texts in larger pieces.
pub struct Output { all: [u8; 256], n: usize, file: i32 }

impl Output {
    pub fn new(file: i32) -> Output { Output { all: [0; 256], n: 0, file } }

    pub fn flush(&mut self) {
        let mut at = 0usize;

        while at < self.n {
            let rest = &self.all[at..self.n];
            let done = #[unsafe(ffi)] output(self.file, rest as *const u8, rest.len());

            if done <= 0 { break; }

            at += done as usize;
        }

        self.n = 0;
    }
}

impl Write for Output {
    fn write(&mut self, text: &[u8]) {
        for x in text {
            if self.n >= 256 { self.flush(); }

            self.all[self.n] = *x;
            self.n += 1;
        }
    }
}

// Returns the code that writes all of `all` and then `end` to `file`.
const fn written(file: Expr, end: Expr, all: &[Expr]) -> Expr {
    let mut body = quote { () };

    for i in 0..all.len() {
        let x = all[i];

        body = quote { { $body; $x.debug(&mut to); } };
    }

    quote {
        {
            let mut to = Output::new($file);

            $body;
            $end.debug(&mut to);
            to.flush();
        }
    }
}

// Write all arguments, one behind the other: to the output, or to that for
// errors, and with an end of the line or without.
pub macro print(all: [Expr]) -> Expr { written(quote { 1 }, quote { "" }, all) }
pub macro println(all: [Expr]) -> Expr { written(quote { 1 }, quote { "\n" }, all) }
pub macro eprint(all: [Expr]) -> Expr { written(quote { 2 }, quote { "" }, all) }
pub macro eprintln(all: [Expr]) -> Expr { written(quote { 2 }, quote { "\n" }, all) }
