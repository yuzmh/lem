// The terminal, on a target with a library for C.

#[when(libc && os != "windows")]
extern "C" {
    #[name("write")]
    fn system_write(file: i32, from: *const u8, size: usize) -> isize;
}

// Windows counts in 32 bits.
#[when(libc && os == "windows")]
extern "C" {
    #[name("write")]
    fn system_write(file: i32, from: *const u8, size: u32) -> i32;
}

#[when(libc && os != "windows")]
fn write_some(file: i32, text: &[u8]) -> isize {
    #[unsafe(ffi)]
    system_write(file, text as *const u8, text.len())
}

#[when(libc && os == "windows")]
fn write_some(file: i32, text: &[u8]) -> isize {
    let size = if text.len() > 0x40000000 {
        0x40000000u32
    } else {
        text.len() as u32
    };

    #[unsafe(ffi)]
    system_write(file, text as *const u8, size) as isize
}

// Sends all bytes, or as many as the system takes.
#[when(libc)]
fn send(file: i32, text: &[u8]) {
    let mut at = 0usize;

    while at < text.len() {
        let done = write_some(file, &text[at..]);

        if done <= 0 {
            break;
        }

        at += done as usize;
    }
}

// A file of the system, which gets texts in pieces of up to 256 bytes. `flush` sends what is
// left.
#[when(libc)]
pub struct Output {
    all: [u8; 256],
    n: usize,
    file: i32,
}

#[when(libc)]
impl Output {
    pub const fn new(file: i32) -> Output {
        Output {
            all: [0; 256],
            n: 0,
            file,
        }
    }

    pub fn flush(&mut self) {
        send(self.file, &self.all[..self.n]);
        self.n = 0;
    }
}

#[when(libc)]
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

// Returns the code that writes all of `all` and then `end` to `file`.
#[when(libc)]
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
#[when(libc)]
pub macro print(all: [Expr]) -> Expr {
    written(quote { 1 }, quote { "" }, all)
}

#[when(libc)]
pub macro println(all: [Expr]) -> Expr {
    written(quote { 1 }, quote { "\n" }, all)
}

#[when(libc)]
pub macro eprint(all: [Expr]) -> Expr {
    written(quote { 2 }, quote { "" }, all)
}

#[when(libc)]
pub macro eprintln(all: [Expr]) -> Expr {
    written(quote { 2 }, quote { "\n" }, all)
}
