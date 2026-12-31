// Other programs.

use alloc::{Str, Vec};
use core::ptr;
use sys::{again, checked, ended, Error};

extern "C" {
    fn fork() -> i32;
    fn execvp(name: *const u8, args: *const *const u8) -> i32;
    fn waitpid(id: i32, status: *mut i32, how: i32) -> i32;
    fn pipe(ends: *mut i32) -> i32;
    fn dup2(from: i32, to: i32) -> i32;
    fn fcntl(file: i32, what: i32, ...) -> i32;
    fn _exit(code: i32) -> never;

    #[name("read")]
    fn get(file: i32, to: *mut u8, size: usize) -> isize;

    #[name("write")]
    fn give(file: i32, from: *const u8, size: usize) -> isize;

    #[name("close")]
    fn shut(file: i32) -> i32;
}

// One end of a pipe.
struct End(i32);

impl Drop for End {
    fn drop(&mut self) {
        #[unsafe(ffi)]
        shut(self.0);
    }
}

fn shut_now(end: End) {}

// The end to read, and that to write. Other programs do not get them.
fn piped() -> Result<(End, End), Error> {
    let mut ends = [0i32; 2];

    checked(#[unsafe(ffi)] pipe(&mut ends as *mut i32))?;

    #[unsafe(ffi)]
    for i in 0..2 {
        fcntl(ends[i], 2, 1i32);
    }

    Ok((End(ends[0]), End(ends[1])))
}

impl End {
    // All bytes until the other end is closed.
    fn rest(&self) -> Result<Vec<u8>, Error> {
        let mut all = Vec::new();
        let mut part = [0u8; 4096];

        loop {
            let n = again(|| #[unsafe(ffi)] get(self.0, &mut part as *mut u8, 4096))? as usize;

            if n == 0 {
                return Ok(all);
            }

            all.extend(&part[..n]);
        }
    }
}

// What a program left: its code, and what it wrote to its output.
pub struct Output {
    pub code: i32,
    pub bytes: Vec<u8>,
}

// A program to run, with its arguments.
pub struct Command {
    // The name first, each with a zero at its end.
    words: Vec<Str>,
    // Whether a text had a zero inside.
    wrong: bool,
}

impl Command {
    // The program `name`, which is looked for as a shell does.
    pub fn new(name: &str) -> Self {
        Self { words: Vec::new(), wrong: false }.arg(name)
    }

    // Adds one argument. No shell reads it, so nothing in it has a meaning.
    pub fn arg(self, word: &str) -> Self {
        let mut all = self;

        match ended(word) {
            Ok(word) => all.words.push(word),
            Err(_) => all.wrong = true,
        }

        all
    }

    // Starts the program, with its output to `out` if there is one, and returns its number.
    fn start(&self, out: Option<&End>) -> Result<i32, Error> {
        if self.wrong {
            return Err(Error::INVALID);
        }

        // All is ready before `fork`, since only simple functions of C may be called behind it.
        let mut words = Vec::with(self.words.len() + 1);

        for word in &self.words {
            words.push(word.bytes() as *const u8);
        }

        words.push(ptr::null::<u8>());

        let (why, tell) = piped()?;

        std::flush();

        let id = checked(#[unsafe(ffi)] fork())?;

        if id == 0 {
            #[unsafe(mem, ffi)]
            {
                if let Some(out) = out {
                    dup2(out.0, 1);
                }

                execvp(words[0], &words[0] as *const *const u8);

                let code = Error::last().code();

                give(tell.0, &code as *const i32 as *const u8, 4);
                _exit(127);
            }
        }

        shut_now(tell);

        // The pipe is closed without a word if the program began.
        let said = why.rest()?;

        if said.len() == 4 {
            let mut code = 0i32;

            #[unsafe(mem)]
            __copy(&said[0] as *const u8, &mut code as *mut i32 as *mut u8, 4);

            ended_by(id)?;
            return Err(Error::new(code));
        }

        Ok(id)
    }

    // Runs the program until it ends, and returns its code.
    pub fn run(&self) -> Result<i32, Error> {
        ended_by(self.start(None)?)
    }

    // Runs the program, and keeps what it writes to its output.
    pub fn output(&self) -> Result<Output, Error> {
        let (from, to) = piped()?;
        let id = self.start(Some(&to))?;

        shut_now(to);

        let bytes = from.rest()?;

        Ok(Output { code: ended_by(id)?, bytes })
    }
}

// Waits for a program. One that a signal ends has a code above 128, as in a shell.
fn ended_by(id: i32) -> Result<i32, Error> {
    let mut status = 0i32;

    again(|| #[unsafe(ffi)] waitpid(id, &mut status as *mut i32, 0))?;
    Ok(if status & 127 == 0 { status >> 8 & 255 } else { 128 + (status & 127) })
}
