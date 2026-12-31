// WebAssembly with the interface for systems, whose library for C is much like that of Unix. It
// has no other programs, so there is no `spawn`.

use alloc::Str;
use sys::{checked, ended, posix, Error, How, Info, Kind};
use time::SEC;

pub use sys::posix::{
    absolute, args, copy, exists, go, here, home, input, issep, make, message, open, opened, read,
    remove, rename, seek, set, shut, temp_dir, var, vars, write, writable, Folder, DRIVES, SEP,
};

// Errors.

extern "C" {
    #[name("__errno_location")]
    pub fn place() -> *const i32;
}

pub const MISSING: i32 = 44;
pub const AGAIN: i32 = 27;
pub const DENIED: i32 = 2;
pub const EXISTS: i32 = 20;
pub const INVALID: i32 = 28;
pub const RANGE: i32 = 68;

// Output.

extern "C" {
    fn fwrite(from: *const u8, size: usize, n: usize, file: *mut u8) -> usize;

    static stdout: *mut u8;
    static stderr: *mut u8;
}

// Sends what was printed. 1 is the output, and 2 is that for errors.
#[inline]
pub fn send(file: u32, text: &[u8]) {
    #[unsafe(ffi)]
    fwrite(text as *const u8, 1, text.len(), if file == 1 { stdout } else { stderr });
}

// Files.

extern "C" {
    #[name("open")]
    pub fn open_at(path: *const u8, flags: i32, ...) -> i32;
    pub fn lseek(file: i32, at: i64, from: i32) -> i64;

    #[name("stat")]
    fn follows(path: *const u8, to: *mut Stat) -> i32;

    #[name("lstat")]
    fn keeps(path: *const u8, to: *mut Stat) -> i32;
}

pub const fn flags(how: How) -> i32 {
    // `O_RDONLY`, `O_WRONLY`, `O_CREAT`, `O_TRUNC`, `O_APPEND` and `O_EXCL`.
    match how {
        How::Read => 0x4000000,
        How::Create => 0x10000000 | 0x1000 | 0x8000,
        How::Append => 0x10000000 | 0x1000 | 1,
        How::New => 0x10000000 | 0x1000 | 0x4000,
    }
}

// There are no permissions.
pub fn keep_mode(file: i32, mode: u32) {}

pub const TEMP: &str = "/tmp";

#[repr(c)]
struct Stat {
    dev: u64,
    ino: u64,
    nlink: u64,
    mode: u32,
    owner: (u32, u32),
    pad: u32,
    rdev: u64,
    size: u64,
    blksize: i32,
    blocks: i64,
    atime: (i64, isize),
    mtime: (i64, isize),
    ctime: (i64, isize),
    rest: [u64; 3],
}

// What the system knows of a file. With `follow`, a link stands for what it leads to.
pub fn stat(path: &str, follow: bool) -> Result<Info, Error> {
    let c = ended(path)?;

    // Room for it.
    let mut room = [0u64; 32];
    let to = &mut room as *mut u64 as *mut Stat;
    let from = c.bytes() as *const u8;

    checked(#[unsafe(ffi)] if follow { follows(from, to) } else { keeps(from, to) })?;

    #[unsafe(mem)]
    let x = &*(to as *const Stat);
    let kind = match x.mode & 0xf000 {
        0x4000 => Kind::Folder,
        0x8000 => Kind::File,
        0xa000 => Kind::Link,
        _ => Kind::Other,
    };

    Ok(Info {
        size: x.size,
        modified: nanos(x.mtime),
        accessed: nanos(x.atime),
        kind,
        writable: writable(path),
        mode: x.mode & 0xfff,
        dev: x.dev,
        ino: x.ino,
    })
}

// Times before 1970 count as 1970.
fn nanos(time: (i64, isize)) -> u64 {
    if time.0 < 0 { 0 } else { time.0 as u64 *% SEC +% time.1 as u64 }
}

// Folders.

extern "C" {
    pub fn opendir(path: *const u8) -> *mut u8;
    pub fn readdir(dir: *mut u8) -> *const u8;
}

pub const NAME: usize = 9;
pub const TYPE: usize = 8;
pub const DIR: u8 = 3;
pub const REG: u8 = 4;
pub const LNK: u8 = 7;

// The environment.

extern "C" {
    #[name("environ")]
    static VARS: *const *const u8;
}

pub fn environ() -> *const *const *const u8 {
    #[unsafe(ffi)]
    let at = &VARS as *const *const *const u8;

    at
}

// Time.

#[repr(c)]
struct Spec {
    secs: i64,
    nanos: isize,
}

extern "C" {
    static _CLOCK_MONOTONIC: u8;
    static _CLOCK_REALTIME: u8;

    fn clock_gettime(clock: *const u8, to: *mut Spec) -> i32;
    fn nanosleep(time: *const Spec, left: *mut Spec) -> i32;
}

fn clock(which: *const u8) -> u64 {
    let mut t = Spec { secs: 0, nanos: 0 };

    #[unsafe(ffi)]
    clock_gettime(which, &mut t as *mut Spec);
    t.secs as u64 *% SEC +% t.nanos as u64
}

pub fn now() -> u64 {
    #[unsafe(ffi)]
    clock(&_CLOCK_MONOTONIC as *const u8)
}

pub fn unix() -> u64 {
    #[unsafe(ffi)]
    clock(&_CLOCK_REALTIME as *const u8)
}

pub fn sleep(nanos: u64) {
    let mut left = Spec { secs: (nanos / SEC) as i64, nanos: (nanos % SEC) as isize };
    let at = &mut left as *mut Spec;

    #[unsafe(ffi)]
    nanosleep(at as *const Spec, at);
}
