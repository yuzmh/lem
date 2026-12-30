// The output of a program, which needs a system.

#[when(os != "none")]
extern "C" {
    #[name("write")]
    fn systemwrite(file: i32, from: *const u8, size: usize) -> isize;
}

// A file of the system, which gets texts in larger pieces. `flush` sends what is left.
#[when(os != "none")]
pub struct Output {
    all: [u8; 256],
    n: usize,
    file: i32,
}

#[when(os != "none")]
impl Output {
    pub fn new(file: i32) -> Output {
        Output {
            all: [0; 256],
            n: 0,
            file,
        }
    }

    pub fn flush(&mut self) {
        send(self.file, &self.all[0..self.n]);
        self.n = 0;
    }
}

#[when(os != "none")]
impl Write for Output {
    fn write(&mut self, text: &[u8]) {
        if text.len() > 256 - self.n {
            self.flush();

            if text.len() >= 256 {
                send(self.file, text);
                return;
            }
        }

        let from = text as *const u8;
        let to = (&mut self.all as *mut u8).at(self.n);

        #[unsafe(mem)]
        for i in 0..text.len() {
            *to.at(i) = *from.at(i);
        }

        self.n += text.len();
    }
}

// Sends all bytes, or as many as the system takes.
#[when(os != "none")]
fn send(file: i32, text: &[u8]) {
    let mut at = 0usize;

    while at < text.len() {
        let rest = &text[at..text.len()];
        let done = #[unsafe(ffi)]
        systemwrite(file, rest as *const u8, rest.len());

        if done <= 0 {
            break;
        }

        at += done as usize;
    }
}

// Returns the code that writes all of `all` and then `end` to `file`.
#[when(os != "none")]
const fn written(file: Expr, end: Expr, all: &[Expr]) -> Expr {
    let mut body = quote { () };

    for i in 0..all.len() {
        let x = all[i];

        body = quote {
            {
                $body;
                $x.debug(&mut to);
            }
        };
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

// Write all arguments, one behind the other: to the output, or to that for errors, and with an
// end of the line or without.
#[when(os != "none")]
pub macro print(all: [Expr]) -> Expr {
    written(quote { 1 }, quote { "" }, all)
}

#[when(os != "none")]
pub macro println(all: [Expr]) -> Expr {
    written(quote { 1 }, quote { "\n" }, all)
}

#[when(os != "none")]
pub macro eprint(all: [Expr]) -> Expr {
    written(quote { 2 }, quote { "" }, all)
}

#[when(os != "none")]
pub macro eprintln(all: [Expr]) -> Expr {
    written(quote { 2 }, quote { "\n" }, all)
}
