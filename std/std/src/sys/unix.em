// Systems like Unix. Where they differ, `when` stands before the number or the name.

use alloc::{fmt, Str, Vec};
use core::ptr;
use sys::{again, checked, ended, posix, Error, How, Info, Kind};
use time::SEC;

pub use sys::posix::{
    absolute, args, copy, exists, go, here, home, input, issep, make, message, open, opened, read,
    remove, rename, seek, set, shut, temp_dir, var, vars, write, writable, Folder, DRIVES, SEP,
};

// Errors.

extern "C" {
    #[when(os == "linux" && abi != "android" || os == "hurd" || os == "emscripten")]
    #[name("__errno_location")]
    pub fn place() -> *const i32;

    #[when(apple || os == "freebsd" || os == "dragonfly")]
    #[name("__error")]
    pub fn place() -> *const i32;

    #[when(os == "solaris")]
    #[name("___errno")]
    pub fn place() -> *const i32;

    #[when(abi == "android" || os == "netbsd" || os == "openbsd")]
    #[name("__errno")]
    pub fn place() -> *const i32;
}

pub const MISSING: i32 = 2;
pub const AGAIN: i32 = 4;
pub const DENIED: i32 = 13;
pub const EXISTS: i32 = 17;
pub const INVALID: i32 = 22;
pub const RANGE: i32 = 34;

// Output.

// Sends what was printed. 1 is the output, and 2 is that for errors.
#[when(!(os == "netbsd" || os == "openbsd" || os == "solaris" || os == "aix"))]
extern "C" {
    fn fwrite(from: *const u8, size: usize, n: usize, file: *mut u8) -> usize;

    #[when(apple || os == "freebsd" || os == "dragonfly")]
    #[name("__stdoutp")]
    static stdout: *mut u8;

    #[when(apple || os == "freebsd" || os == "dragonfly")]
    #[name("__stderrp")]
    static stderr: *mut u8;

    #[when(!(apple || os == "freebsd" || os == "dragonfly"))]
    static stdout: *mut u8;

    #[when(!(apple || os == "freebsd" || os == "dragonfly"))]
    static stderr: *mut u8;
}

#[when(!(os == "netbsd" || os == "openbsd" || os == "solaris" || os == "aix"))]
#[inline]
pub fn send(file: u32, text: &[u8]) {
    #[unsafe(ffi)]
    fwrite(text as *const u8, 1, text.len(), if file == 1 { stdout } else { stderr });
}

// These only have macros of C for them.
#[when(os == "netbsd" || os == "openbsd" || os == "solaris" || os == "aix")]
pub fn send(file: u32, text: &[u8]) {
    let _ = write(file as i32, text);
}

// Files.

// glibc needs other names for offsets of 64 bits where addresses have 32, and so does Solaris.
extern "C" {
    #[when(!(word == "32" && (os == "solaris" || os == "linux" && abi != "musl")))]
    #[name("open")]
    pub fn open_at(path: *const u8, flags: i32, ...) -> i32;

    #[when(word == "32" && (os == "solaris" || os == "linux" && abi != "musl"))]
    #[name("open64")]
    pub fn open_at(path: *const u8, flags: i32, ...) -> i32;

    #[when(!(word == "32" && (os == "solaris" || os == "linux" && abi != "musl")))]
    pub fn lseek(file: i32, at: i64, from: i32) -> i64;

    #[when(word == "32" && (os == "solaris" || os == "linux" && abi != "musl"))]
    #[name("lseek64")]
    pub fn lseek(file: i32, at: i64, from: i32) -> i64;

    fn fchmod(file: i32, mode: u32) -> i32;
}

// The flags of `open` to write, to create, to append, to fail for a file that is there, to empty
// it, and not to give it to other programs.
#[when((os == "linux" || os == "emscripten") && !(arch == "mips" || arch == "mipsel"
    || arch == "mips64" || arch == "mips64el" || arch == "sparc" || arch == "sparc64"))]
const FLAGS: [i32; 6] = [1, 0x40, 0x400, 0x80, 0x200, 0x80000];

#[when(os == "linux" && (arch == "mips" || arch == "mipsel" || arch == "mips64"
    || arch == "mips64el"))]
const FLAGS: [i32; 6] = [1, 0x100, 8, 0x400, 0x200, 0x80000];

#[when(os == "linux" && (arch == "sparc" || arch == "sparc64"))]
const FLAGS: [i32; 6] = [1, 0x200, 8, 0x800, 0x400, 0x400000];

#[when(apple)]
const FLAGS: [i32; 6] = [1, 0x200, 8, 0x800, 0x400, 0x1000000];

#[when(os == "freebsd")]
const FLAGS: [i32; 6] = [1, 0x200, 8, 0x800, 0x400, 0x100000];

#[when(os == "netbsd")]
const FLAGS: [i32; 6] = [1, 0x200, 8, 0x800, 0x400, 0x400000];

#[when(os == "openbsd")]
const FLAGS: [i32; 6] = [1, 0x200, 8, 0x800, 0x400, 0x10000];

#[when(os == "dragonfly")]
const FLAGS: [i32; 6] = [1, 0x200, 8, 0x800, 0x400, 0x20000];

#[when(os == "solaris")]
const FLAGS: [i32; 6] = [1, 0x100, 8, 0x400, 0x200, 0x800000];

pub const fn flags(how: How) -> i32 {
    let [write, create, append, excl, trunc, own] = FLAGS;

    own | match how {
        How::Read => 0,
        How::Create => write | create | trunc,
        How::Append => write | create | append,
        How::New => write | create | excl,
    }
}

pub fn keep_mode(file: i32, mode: u32) {
    #[unsafe(ffi)]
    fchmod(file, mode);
}

#[when(abi == "android")]
pub const TEMP: &str = "/data/local/tmp";

#[when(abi != "android")]
pub const TEMP: &str = "/tmp";

// What the system knows of a file. With `follow`, a link stands for what it leads to.
pub fn stat(path: &str, follow: bool) -> Result<Info, Error> {
    let c = ended(path)?;
    let (mode, dev, ino, size, atime, mtime) = raw(c.bytes() as *const u8, follow)?;
    let kind = match mode & 0xf000 {
        0x4000 => Kind::Folder,
        0x8000 => Kind::File,
        0xa000 => Kind::Link,
        _ => Kind::Other,
    };

    Ok(Info {
        size,
        modified: nanos(mtime),
        accessed: nanos(atime),
        kind,
        writable: writable(path),
        mode: mode & 0xfff,
        dev,
        ino,
    })
}

// Times before 1970 count as 1970.
fn nanos(time: (i64, u32)) -> u64 {
    if time.0 < 0 { 0 } else { time.0 as u64 *% SEC +% time.1 as u64 }
}

// Linux has one layout for all processors, behind a call of the system that needs no new library
// for C. Android has it from version 11 on.
#[when(os == "linux")]
#[repr(c)]
struct Statx {
    mask: u32,
    blksize: u32,
    attributes: u64,
    nlink: u32,
    uid: u32,
    gid: u32,
    mode: u16,
    spare: u16,
    ino: u64,
    size: u64,
    blocks: u64,
    attributes_mask: u64,
    atime: (i64, u32, i32),
    btime: (i64, u32, i32),
    ctime: (i64, u32, i32),
    mtime: (i64, u32, i32),
    rdev: (u32, u32),
    dev: (u32, u32),
    rest: [u64; 14],
}

#[when(os == "linux" && arch == "x86_64" && abi != "gnux32" && abi != "muslx32")]
const STATX: isize = 332;

#[when(os == "linux" && (abi == "gnux32" || abi == "muslx32"))]
const STATX: isize = 0x40000000 + 332;

#[when(os == "linux" && arch == "x86")]
const STATX: isize = 383;

#[when(os == "linux" && (arch == "aarch64" || arch == "aarch64_be" || arch == "riscv64"
    || arch == "riscv32" || arch == "riscv64be" || arch == "riscv32be" || arch == "loongarch64"
    || arch == "loongarch32" || arch == "hexagon" || arch == "csky" || arch == "arc"))]
const STATX: isize = 291;

#[when(os == "linux" && (arch == "arm" || arch == "armeb" || arch == "thumb"
    || arch == "thumbeb"))]
const STATX: isize = 397;

#[when(os == "linux" && (arch == "powerpc64le" || arch == "powerpc64" || arch == "powerpcle"
    || arch == "powerpc"))]
const STATX: isize = 383;

#[when(os == "linux" && arch == "s390x")]
const STATX: isize = 379;

#[when(os == "linux" && (arch == "mips" || arch == "mipsel"))]
const STATX: isize = 4366;

#[when(os == "linux" && (arch == "mips64" || arch == "mips64el") && word == "64")]
const STATX: isize = 5326;

#[when(os == "linux" && (arch == "mips64" || arch == "mips64el") && word == "32")]
const STATX: isize = 6330;

#[when(os == "linux" && (arch == "sparc" || arch == "sparc64"))]
const STATX: isize = 360;

#[when(os == "linux" && arch == "m68k")]
const STATX: isize = 379;

#[when(os == "linux" && arch == "xtensa")]
const STATX: isize = 351;

#[when(os == "linux")]
extern "C" {
    fn syscall(number: isize, ...) -> isize;
}

// Mode, device, number, size, and the times of the last read and the last write.
type Raw = (u32, u64, u64, u64, (i64, u32), (i64, u32));

#[when(os == "linux")]
fn raw(path: *const u8, follow: bool) -> Result<Raw, Error> {
    let mut room = [0u64; 32];
    let to = &mut room as *mut u64 as *mut Statx;
    // From the current folder, and `AT_SYMLINK_NOFOLLOW`.
    let how: i32 = if follow { 0 } else { 0x100 };

    checked(
        #[unsafe(ffi)]
        syscall(STATX, -100i32, path, how, 0x7ffu32, to),
    )?;

    #[unsafe(mem)]
    let x = &*(to as *const Statx);
    let dev = (x.dev.0 as u64) << 32 | x.dev.1 as u64;

    Ok((x.mode as u32, dev, x.ino, x.size, (x.atime.0, x.atime.1), (x.mtime.0, x.mtime.1)))
}

// The layouts of `struct stat` of the others. Times are seconds and nanoseconds.
#[when(apple)]
#[repr(c)]
struct Stat {
    dev: i32,
    mode: u16,
    nlink: u16,
    ino: u64,
    owner: (u32, u32),
    rdev: i32,
    atime: (i64, isize),
    mtime: (i64, isize),
    ctime: (i64, isize),
    btime: (i64, isize),
    size: u64,
    rest: [u64; 5],
}

#[when(os == "freebsd" && arch != "x86")]
#[repr(c)]
struct Stat {
    dev: u64,
    ino: u64,
    nlink: u64,
    mode: u16,
    pad: u16,
    owner: (u32, u32),
    pad2: i32,
    rdev: u64,
    atime: (i64, isize),
    mtime: (i64, isize),
    ctime: (i64, isize),
    btime: (i64, isize),
    size: u64,
    rest: [u64; 13],
}

// Times of i386 have 32 bits, with the upper half in front.
#[when(os == "freebsd" && arch == "x86")]
#[repr(c)]
struct Stat {
    dev: u64,
    ino: u64,
    nlink: u64,
    mode: u16,
    pad: u16,
    owner: (u32, u32),
    pad2: i32,
    rdev: u64,
    ahigh: i32,
    atime: (u32, isize),
    mhigh: i32,
    mtime: (u32, isize),
    chigh: i32,
    ctime: (u32, isize),
    bhigh: i32,
    btime: (u32, isize),
    size: u64,
    rest: [u64; 13],
}

#[when(os == "netbsd")]
#[repr(c)]
struct Stat {
    dev: u64,
    mode: u32,
    ino: u64,
    nlink: u32,
    owner: (u32, u32),
    rdev: u64,
    atime: (i64, isize),
    mtime: (i64, isize),
    ctime: (i64, isize),
    btime: (i64, isize),
    size: u64,
    rest: [u64; 4],
}

#[when(os == "openbsd")]
#[repr(c)]
struct Stat {
    mode: u32,
    dev: i32,
    ino: u64,
    nlink: u32,
    owner: (u32, u32),
    rdev: i32,
    atime: (i64, isize),
    mtime: (i64, isize),
    ctime: (i64, isize),
    size: u64,
    rest: [u64; 6],
}

#[when(os == "dragonfly")]
#[repr(c)]
struct Stat {
    ino: u64,
    nlink: u32,
    dev: u32,
    mode: u16,
    pad: u16,
    owner: (u32, u32),
    rdev: u32,
    atime: (i64, isize),
    mtime: (i64, isize),
    ctime: (i64, isize),
    size: u64,
    rest: [u64; 8],
}

#[when(os == "solaris" && word == "64")]
#[repr(c)]
struct Stat {
    dev: u64,
    ino: u64,
    mode: u32,
    nlink: u32,
    owner: (u32, u32),
    rdev: u64,
    size: u64,
    atime: (i64, isize),
    mtime: (i64, isize),
    ctime: (i64, isize),
    rest: [u64; 4],
}

extern "C" {
    #[when(apple && arch == "x86_64")]
    #[name("stat$INODE64")]
    fn follows(path: *const u8, to: *mut Stat) -> i32;

    #[when(apple && arch == "x86_64")]
    #[name("lstat$INODE64")]
    fn keeps(path: *const u8, to: *mut Stat) -> i32;

    #[when(os == "netbsd")]
    #[name("__stat50")]
    fn follows(path: *const u8, to: *mut Stat) -> i32;

    #[when(os == "netbsd")]
    #[name("__lstat50")]
    fn keeps(path: *const u8, to: *mut Stat) -> i32;

    #[when(apple && arch != "x86_64" || os == "freebsd" || os == "openbsd" || os == "dragonfly"
        || os == "solaris" && word == "64")]
    #[name("stat")]
    fn follows(path: *const u8, to: *mut Stat) -> i32;

    #[when(apple && arch != "x86_64" || os == "freebsd" || os == "openbsd" || os == "dragonfly"
        || os == "solaris" && word == "64")]
    #[name("lstat")]
    fn keeps(path: *const u8, to: *mut Stat) -> i32;
}

#[when(apple || os == "freebsd" || os == "netbsd" || os == "openbsd" || os == "dragonfly"
    || os == "solaris" && word == "64")]
fn raw(path: *const u8, follow: bool) -> Result<Raw, Error> {
    // Room for any of them.
    let mut room = [0u64; 32];
    let to = &mut room as *mut u64 as *mut Stat;

    checked(#[unsafe(ffi)] if follow { follows(path, to) } else { keeps(path, to) })?;

    #[unsafe(mem)]
    let x = &*(to as *const Stat);

    #[when(!(os == "freebsd" && arch == "x86"))]
    let (atime, mtime) = (x.atime, x.mtime);

    #[when(os == "freebsd" && arch == "x86")]
    let (atime, mtime) = (
        ((x.ahigh as i64) << 32 | x.atime.0 as i64, x.atime.1),
        ((x.mhigh as i64) << 32 | x.mtime.0 as i64, x.mtime.1),
    );

    Ok((
        x.mode as u32,
        x.dev as u64,
        x.ino,
        x.size,
        (atime.0, atime.1 as u32),
        (mtime.0, mtime.1 as u32),
    ))
}

// Folders.

extern "C" {
    #[when(!(os == "netbsd" || apple && arch == "x86_64"))]
    pub fn opendir(path: *const u8) -> *mut u8;

    #[when(apple && arch == "x86_64")]
    #[name("opendir$INODE64")]
    pub fn opendir(path: *const u8) -> *mut u8;

    #[when(os == "netbsd")]
    #[name("__opendir30")]
    pub fn opendir(path: *const u8) -> *mut u8;

    #[when(!(apple && arch == "x86_64" || os == "netbsd"
        || word == "32" && os == "linux" && abi != "musl" && abi != "android"))]
    pub fn readdir(dir: *mut u8) -> *const u8;

    #[when(apple && arch == "x86_64")]
    #[name("readdir$INODE64")]
    pub fn readdir(dir: *mut u8) -> *const u8;

    #[when(os == "netbsd")]
    #[name("__readdir30")]
    pub fn readdir(dir: *mut u8) -> *const u8;

    #[when(word == "32" && os == "linux" && abi != "musl" && abi != "android")]
    #[name("readdir64")]
    pub fn readdir(dir: *mut u8) -> *const u8;
}

// Where the name and the kind are in what `readdir` returns. A kind at 0 is not there.
#[when(os == "linux" || os == "emscripten")]
const ENTRY: (usize, usize) = (19, 18);

#[when(apple)]
const ENTRY: (usize, usize) = (21, 20);

#[when(os == "freebsd" || os == "openbsd")]
const ENTRY: (usize, usize) = (24, 18);

#[when(os == "netbsd")]
const ENTRY: (usize, usize) = (13, 12);

#[when(os == "dragonfly")]
const ENTRY: (usize, usize) = (16, 10);

#[when(os == "solaris")]
const ENTRY: (usize, usize) = (18, 0);

pub const NAME: usize = ENTRY.0;
pub const TYPE: usize = ENTRY.1;
pub const DIR: u8 = 4;
pub const REG: u8 = 8;
pub const LNK: u8 = 10;

// Programs.

extern "C" {
    fn fork() -> i32;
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

    #[when(!apple)]
    #[name("environ")]
    static VARS: *const *const u8;

    #[when(apple)]
    fn _NSGetEnviron() -> *mut *const *const u8;
}

// The variable of C that has the environment.
#[when(!apple)]
pub fn environ() -> *mut *const *const u8 {
    #[unsafe(ffi)]
    {
        &VARS as *const *const *const u8 as *mut *const *const u8
    }
}

#[when(apple)]
pub fn environ() -> *mut *const *const u8 {
    #[unsafe(ffi)]
    _NSGetEnviron()
}

// A file that is closed at its end.
struct End(i32);

impl Drop for End {
    fn drop(&mut self) {
        shut(self.0);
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

    for (name, value) in &posix::vars() {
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
    let temp = file::temp()?;

    file::write(&temp, bytes)?;
    Ok(Feed { end: End(open(&temp, How::Read)?) })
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

    std::flush();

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

// Time.

#[repr(c)]
struct Spec {
    secs: isize,
    nanos: isize,
}

extern "C" {
    fn clock_gettime(clock: i32, to: *mut Spec) -> i32;
    fn nanosleep(time: *const Spec, left: *mut Spec) -> i32;
}

// The clock that nobody sets.
#[when(os == "linux" || os == "emscripten")]
const STEADY: i32 = 1;

#[when(apple)]
const STEADY: i32 = 6;

#[when(os == "netbsd" || os == "openbsd")]
const STEADY: i32 = 3;

#[when(!(os == "linux" || os == "emscripten" || apple || os == "netbsd" || os == "openbsd"))]
const STEADY: i32 = 4;

fn clock(which: i32) -> u64 {
    let mut t = Spec { secs: 0, nanos: 0 };

    #[unsafe(ffi)]
    clock_gettime(which, &mut t as *mut Spec);
    t.secs as u64 *% SEC +% t.nanos as u64
}

pub fn now() -> u64 {
    clock(STEADY)
}

pub fn unix() -> u64 {
    clock(0)
}

pub fn sleep(nanos: u64) {
    let mut left = Spec { secs: (nanos / SEC) as isize, nanos: (nanos % SEC) as isize };
    let at = &mut left as *mut Spec;

    // After a signal, `left` has what is left.
    #[unsafe(ffi)]
    while nanosleep(at as *const Spec, at) != 0 && Error::last() == Error::AGAIN {}
}
