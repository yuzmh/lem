// Other programs.

#![when(os == "windows")]

use alloc::{Str, Vec};
use core::ptr;
use c::checked;
use windows::{env, error::{done, last}, file::{self, How}, wide::wide};

extern "C" {
    fn _open_osfhandle(handle: isize, flags: i32) -> i32;
    fn _get_osfhandle(file: i32) -> isize;

    fn CreatePipe(read: *mut isize, write: *mut isize, how: *const Security, size: u32) -> i32;
    fn SetHandleInformation(handle: isize, mask: u32, flags: u32) -> i32;
    fn CloseHandle(handle: isize) -> i32;
    fn GetStdHandle(which: u32) -> isize;
    fn CreateFileW(
        path: *const u16,
        access: u32,
        share: u32,
        how: *const Security,
        create: u32,
        flags: u32,
        template: isize,
    ) -> isize;
    fn CreateProcessW(
        name: *const u16,
        line: *mut u16,
        process: *const Security,
        thread: *const Security,
        inherit: i32,
        flags: u32,
        environment: *const u16,
        dir: *const u16,
        start: *const Start,
        made: *mut Made,
    ) -> i32;
    fn WaitForSingleObject(handle: isize, millis: u32) -> u32;
    fn GetExitCodeProcess(process: isize, code: *mut u32) -> i32;
    fn TerminateProcess(process: isize, code: u32) -> i32;
    fn GetCurrentProcess() -> isize;
    fn GetCurrentProcessId() -> u32;
    fn DuplicateHandle(
        from: isize,
        handle: isize,
        to: isize,
        copy: *mut isize,
        access: u32,
        inherit: i32,
        options: u32,
    ) -> i32;

    #[name("exit")]
    fn leave(code: i32) -> never;
}

#[repr(c)]
struct Security {
    size: u32,
    descriptor: usize,
    inherit: i32,
}

#[repr(c)]
struct Start {
    size: u32,
    reserved: usize,
    desktop: usize,
    title: usize,
    place: [u32; 7],
    flags: u32,
    show: u16,
    reserved_size: u16,
    reserved_at: usize,
    input: isize,
    output: isize,
    errors: isize,
}

#[repr(c)]
struct Made {
    process: isize,
    thread: isize,
    id: u32,
    thread_id: u32,
}

// Handles that another program can get are only made while one holds this, so that no other one
// gets them by chance.
static SPAWNING: Atomic<u8> = Atomic::new(0);

struct Turn;

impl Turn {
    fn new() -> Self {
        while SPAWNING.cas(0, 1, SeqCst) != 0 {
            __pause();
        }

        Turn
    }
}

impl Drop for Turn {
    fn drop(&mut self) {
        SPAWNING.store(0, SeqCst);
    }
}

// A handle that is closed at its end.
struct Handle(isize);

impl Drop for Handle {
    fn drop(&mut self) {
        #[unsafe(ffi)]
        if self.0 != -1 {
            CloseHandle(self.0);
        }
    }
}

// Adds `word` as the start of programs of C reads it back: in quotes if it has spaces or quotes,
// with the backslashes before a quote doubled.
fn quote(line: &mut Str, word: &str) {
    if !word.empty() && !word.bytes().iter().any(|c| *c == ' ' || *c == '\t' || *c == '"') {
        *line += word;
        return;
    }

    let mut slashes = 0usize;

    line.push('"');

    for c in word.chars() {
        if c == '\\' {
            slashes += 1;
        } else {
            if c == '"' {
                for i in 0..slashes + 1 {
                    line.push('\\');
                }
            }

            slashes = 0;
        }

        line.push(c);
    }

    for i in 0..slashes {
        line.push('\\');
    }

    line.push('"');
}

// Batch files are run by a shell, which reads the arguments again.
fn batch(name: &str) -> bool {
    let mut n = name.len();

    while n > 0 && (name.bytes()[n - 1] == '.' || name.bytes()[n - 1] == ' ') {
        n -= 1;
    }

    if n < 4 || name.bytes()[n - 4] != '.' {
        return false;
    }

    let [a, b, c] = [
        name.bytes()[n - 3].lc(),
        name.bytes()[n - 2].lc(),
        name.bytes()[n - 1].lc(),
    ];

    a == 'b' && b == 'a' && c == 't' || a == 'c' && b == 'm' && c == 'd'
}

// An environment of another program: texts `name=value` with a zero behind each, and one more.
pub struct Block {
    all: Vec<u16>,
}

// The environment of this program with `vars` in it.
pub fn joined(vars: &[(Str, Str)]) -> Result<Block, Error> {
    let mut all = Vec::new();

    for (name, value) in &env::vars_all() {
        if !vars.iter().any(|x| same(&x.0, name)) {
            all.extend(&entry(name, value)?);
        }
    }

    for i in 0..vars.len() {
        let name: &str = &vars[i].0;

        if name.empty() || name.bytes().has(&'=') {
            return Err(Error::INVALID);
        }

        // The last value of a name counts.
        if !vars[i + 1..].iter().any(|x| same(&x.0, name)) {
            all.extend(&entry(name, &vars[i].1)?);
        }
    }

    all.push(0);
    Ok(Block { all })
}

fn entry(name: &str, value: &str) -> Result<Vec<u16>, Error> {
    let mut all = Str::from(name);

    all += "=";
    all += value;
    wide(&all)
}

// Names of the environment do not tell lower from upper case.
fn same(a: &str, b: &str) -> bool {
    if a.len() != b.len() {
        return false;
    }

    for i in 0..a.len() {
        if a.bytes()[i].lc() != b.bytes()[i].lc() {
            return false;
        }
    }

    true
}

// A program that runs.
pub struct Process {
    handle: Handle,
    id: u32,
}

impl Process {
    pub fn id(&self) -> u32 {
        self.id
    }

    pub fn wait(&mut self) -> Result<i32, Error> {
        let mut code = 0u32;

        #[unsafe(ffi)]
        {
            if WaitForSingleObject(self.handle.0, 0xffffffff) == 0xffffffff {
                return Err(last());
            }

            done(GetExitCodeProcess(self.handle.0, &mut code as *mut u32))?;
        }

        Ok(code as i32)
    }

    // One that has ended by itself cannot be ended again, which is no error.
    pub fn kill(&mut self) -> Result<(), Error> {
        #[unsafe(ffi)]
        if TerminateProcess(self.handle.0, 1) == 0 && WaitForSingleObject(self.handle.0, 0) != 0 {
            return Err(last());
        }

        Ok(())
    }
}

// The handle that the other program gets for `which` of this one.
fn standard(which: u32) -> isize {
    #[unsafe(ffi)]
    let handle = GetStdHandle(which);

    // `HANDLE_FLAG_INHERIT`.
    #[unsafe(ffi)]
    SetHandleInformation(handle, 1, 1);
    handle
}

// What another program reads in place of the input of this one.
pub struct Feed {
    handle: Handle,
}

// A file with `bytes` that only the handle knows, so that writing to the program never waits.
pub fn fed(bytes: &[u8]) -> Result<Feed, Error> {
    let path = temp::new_file()?;
    let at = file::open(&path, How::Create)?;
    let result = whole::write_all(at, bytes);

    file::close(at);

    let feed = match result {
        Ok(_) => filled(&path),
        Err(why) => Err(why),
    };

    // It is gone once the last handle is closed.
    let _ = file::remove(&path);

    feed
}

fn filled(path: &str) -> Result<Feed, Error> {
    let path = wide(path)?;
    let inherit = Security { size: __size::<Security>() as u32, descriptor: 0, inherit: 1 };

    // To read, shared with all, and `OPEN_EXISTING`.
    let handle = #[unsafe(ffi)]
    CreateFileW(
        &path[0] as *const u16,
        0x80000000,
        7,
        &inherit as *const Security,
        3,
        0x80,
        0,
    );

    if handle == -1 {
        return Err(last());
    }

    Ok(Feed { handle: Handle(handle) })
}

// What the other end of a pipe gives as input: the output of a program that runs, which `spawn`
// returned.
pub fn piped_from(from: i32) -> Feed {
    #[unsafe(ffi)]
    let handle = _get_osfhandle(from);
    let mut copy = -1isize;

    // A copy that another program can get, as the number is closed then. `DUPLICATE_SAME_ACCESS`.
    #[unsafe(ffi)]
    DuplicateHandle(GetCurrentProcess(), handle, GetCurrentProcess(), &mut copy as *mut isize, 0, 1, 2);
    file::close(from);
    Feed { handle: Handle(copy) }
}

// Ends the program that runs this.
pub fn exit(code: i32) -> never {
    #[unsafe(ffi)]
    leave(code)
}

// The number of the program that runs this.
pub fn id() -> u32 {
    #[unsafe(ffi)]
    GetCurrentProcessId()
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
    if batch(&words[0]) {
        return Err(Error::INVALID);
    }

    let mut line = Str::new();

    for i in 0..words.len() {
        if i > 0 {
            line.push(' ');
        }

        quote(&mut line, &words[i]);
    }

    let mut line = wide(&line)?;
    let dir_wide = wide(dir)?;
    let inherit = Security { size: __size::<Security>() as u32, descriptor: 0, inherit: 1 };
    let turn = Turn::new();
    let (mut from, mut to) = (Handle(-1), Handle(-1));

    if capture {
        #[unsafe(ffi)]
        {
            done(CreatePipe(
                &mut from.0 as *mut isize,
                &mut to.0 as *mut isize,
                &inherit as *const Security,
                0,
            ))?;
            SetHandleInformation(from.0, 1, 0);
        }
    }

    let start = Start {
        size: __size::<Start>() as u32,
        reserved: 0,
        desktop: 0,
        title: 0,
        place: [0; 7],
        // `STARTF_USESTDHANDLES`.
        flags: 0x100,
        show: 0,
        reserved_size: 0,
        reserved_at: 0,
        input: match &feed {
            Some(x) => x.handle.0,
            None => standard(0xfffffff6),
        },
        output: if capture { to.0 } else { standard(0xfffffff5) },
        errors: standard(0xfffffff4),
    };
    let mut made = Made { process: 0, thread: 0, id: 0, thread_id: 0 };

    io::flush();

    let env = match &block {
        Some(block) => &block.all[0] as *const u16,
        None => ptr::null::<u16>(),
    };
    let at = if dir.empty() { ptr::null::<u16>() } else { &dir_wide[0] as *const u16 };

    // `CREATE_UNICODE_ENVIRONMENT`.
    done(
        #[unsafe(ffi)]
        CreateProcessW(
            ptr::null::<u16>(),
            &mut line[0] as *mut u16,
            ptr::null::<Security>(),
            ptr::null::<Security>(),
            1,
            0x400,
            env,
            at,
            &start as *const Start,
            &mut made as *mut Made,
        ),
    )?;

    #[unsafe(ffi)]
    CloseHandle(made.thread);

    let from = if capture {
        let handle = replace(&mut from.0, -1);

        #[unsafe(ffi)]
        let file = _open_osfhandle(handle, 0x8000);

        Some(checked(file)?)
    } else {
        None
    };

    Ok((Process { handle: Handle(made.process), id: made.id }, from))
}
