// Other programs.

#![when(unix)]

use alloc::{fmt, Str, Vec};
use core::ptr;
use c::{again, checked, ended};
use unix::{env::environ, file::{close, open, read, How, FLAGS}};

extern "C" {
    fn fork() -> i32;
    fn getpid() -> i32;

    #[name("exit")]
    fn leave(code: i32) -> never;
    fn execvp(name: *const u8, args: *const *const u8) -> i32;
    fn waitpid(id: i32, status: *mut i32, how: i32) -> i32;
    fn dup2(from: i32, to: i32) -> i32;
    fn chdir(path: *const u8) -> i32;
    fn _exit(code: i32) -> never;

    #[name("kill")]
    fn signal(id: i32, which: i32) -> i32;

    #[name("write")]
    fn tell(file: i32, from: *const u8, size: usize) -> isize;

    #[when(!apple)]
    fn pipe2(ends: *mut i32, flags: i32) -> i32;

    #[when(apple)]
    fn pipe(ends: *mut i32) -> i32;

    #[when(apple)]
    fn fcntl(file: i32, what: i32, ...) -> i32;

    #[name("pthread_create")]
    fn thread(to: *mut usize, how: *const u8, run: fn(*mut u8) -> *mut u8, with: *mut u8) -> i32;

    #[name("pthread_detach")]
    fn detach(id: usize) -> i32;
}

// A file that is closed at its end.
struct End(i32);

impl Drop for End {
    fn drop(&mut self) {
        close(self.0);
    }
}

fn shut_now(end: End) {}

// The end to read, and that to write. Other programs do not get them.
fn piped() -> Result<(End, End), Error> {
    let mut ends = [0i32; 2];

    #[when(!apple)]
    checked(#[unsafe(ffi)] pipe2(&mut ends as *mut i32, FLAGS[5]))?;

    #[when(apple)]
    #[unsafe(ffi)]
    {
        checked(pipe(&mut ends as *mut i32))?;

        for i in 0..2 {
            // `F_SETFD` and `FD_CLOEXEC`.
            fcntl(ends[i], 2, 1i32);
        }
    }

    Ok((End(ends[0]), End(ends[1])))
}

// A program that runs.
pub struct Process {
    id: i32,
    ended: bool,
}

// A code above 128 is for a signal that ended it, as in a shell.
fn code(status: i32) -> i32 {
    if status & 127 == 0 { status >> 8 & 255 } else { 128 + (status & 127) }
}

impl Process {
    pub fn id(&self) -> u32 {
        self.id as u32
    }

    pub fn wait(&mut self) -> Result<i32, Error> {
        let mut status = 0i32;

        again(|| #[unsafe(ffi)] waitpid(self.id, &mut status as *mut i32, 0))?;
        self.ended = true;
        Ok(code(status))
    }

    pub fn kill(&mut self) -> Result<(), Error> {
        // Until it is waited for, the number is still its own.
        checked(#[unsafe(ffi)] signal(self.id, 9))?;
        Ok(())
    }
}

// Waits for a program that nobody waits for, so that it does not stay behind as a zombie.
fn reap(id: *mut u8) -> *mut u8 {
    let mut status = 0i32;
    let pid = id as usize as i32;

    let _ = again(|| #[unsafe(ffi)] waitpid(pid, &mut status as *mut i32, 0));

    id
}

impl Drop for Process {
    fn drop(&mut self) {
        let mut status = 0i32;

        // `WNOHANG`: if it still runs, a thread waits for it.
        #[unsafe(ffi)]
        if !self.ended && waitpid(self.id, &mut status as *mut i32, 1) == 0 {
            let mut at = 0usize;
            let none = 0 as usize as *const u8;

            if thread(&mut at as *mut usize, none, reap, self.id as usize as *mut u8) == 0 {
                detach(at);
            }
        }
    }
}

// An environment of another program: texts `name=value` for C, with a zero at the end of each.
pub struct Block {
    all: Vec<Str>,
}

// The environment of this program with `vars` in it.
pub fn joined(vars: &[(Str, Str)]) -> Result<Block, Error> {
    let mut all = Vec::new();

    for (name, value) in &posix::env::vars() {
        if !vars.iter().any(|x| *x.0 == **name) {
            all.push(ended(&fmt!(name, "=", value))?);
        }
    }

    for i in 0..vars.len() {
        let name: &str = &vars[i].0;

        if name.empty() || name.bytes().has(&'=') {
            return Err(Error::INVALID);
        }

        // The last value of a name counts.
        if !vars[i + 1..].iter().any(|x| *x.0 == *name) {
            all.push(ended(&fmt!(name, "=", &vars[i].1))?);
        }
    }

    Ok(Block { all })
}

// Pointers to the texts, with a null behind them.
fn pointers(all: &[Str]) -> Vec<*const u8> {
    let mut at = Vec::with(all.len() + 1);

    for word in all {
        at.push(word.bytes() as *const u8);
    }

    at.push(ptr::null::<u8>());
    at
}

// What another program reads in place of the input of this one.
pub struct Feed {
    end: End,
}

// A file with `bytes` that only the number knows, so that writing to the program never waits.
pub fn fed(bytes: &[u8]) -> Result<Feed, Error> {
    let path = temp::new_file()?;
    let result = filled(&path, bytes);
    let _ = file::remove(&path);

    result
}

fn filled(path: &str, bytes: &[u8]) -> Result<Feed, Error> {
    let at = End(open(path, How::Create)?);

    whole::write_all(at.0, bytes)?;
    shut_now(at);
    Ok(Feed { end: End(open(path, How::Read)?) })
}

// What the other end of a pipe gives as input: the output of a program that runs, which `spawn`
// returned.
pub fn piped_from(from: i32) -> Feed {
    Feed { end: End(from) }
}

// Ends the program that runs this.
pub fn exit(code: i32) -> never {
    #[unsafe(ffi)]
    leave(code)
}

// The number of the program that runs this.
pub fn id() -> u32 {
    #[unsafe(ffi)]
    getpid() as u32
}

// Starts a program. `words` are its name and its arguments, `dir` is the folder to run it in, or
// empty. With `capture`, what it writes comes from the file that is returned.
pub fn spawn(
    words: &[Str],
    dir: &str,
    block: Option<Block>,
    feed: Option<Feed>,
    capture: bool,
) -> Result<(Process, Option<i32>), Error> {
    let mut all = Vec::with(words.len());

    for word in words {
        all.push(ended(word)?);
    }

    // All is ready before `fork`, since only simple functions of C may be called behind it.
    let words = pointers(&all);
    let dir = ended(dir)?;
    let env = match &block {
        Some(block) => pointers(&block.all),
        None => Vec::new(),
    };
    let place = environ();
    let (from, out) = if capture {
        let (from, out) = piped()?;

        (Some(from), Some(out))
    } else {
        (None, None)
    };
    let (why, said) = piped()?;

    io::flush();

    let id = checked(#[unsafe(ffi)] fork())?;

    if id == 0 {
        #[unsafe(mem, ffi)]
        {
            if let Some(x) = &feed {
                dup2(x.end.0, 0);
            }

            if let Some(x) = &out {
                dup2(x.0, 1);
            }

            if dir.len() == 1 || chdir(dir.bytes() as *const u8) == 0 {
                if env.len() != 0 {
                    *place = &env[0] as *const *const u8;
                }

                execvp(words[0], &words[0] as *const *const u8);
            }

            let code = Error::last().code();

            tell(said.0, &code as *const i32 as *const u8, 4);
            _exit(127);
        }
    }

    shut_now(said);

    let mut process = Process { id, ended: false };

    // The pipe is closed without a word if the program began.
    let mut code = 0i32;
    let n = #[unsafe(mem)]
    {
        let to = __slice_mut(&mut code as *mut i32 as *mut u8, 4);

        read(why.0, to)?
    };

    if n == 4 {
        process.wait()?;
        return Err(Error::new(code));
    }

    let from = match from {
        Some(mut x) => Some(replace(&mut x.0, -1)),
        None => None,
    };

    Ok((process, from))
}
