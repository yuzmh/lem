// Files and folders.

#![when(os == "wasi")]

use c::{checked, ended};
use info::SEC;

pub use info::{How, Info, Kind};
pub use posix::file::{
    absolute, close, copy, exists, go, here, input, issep, link, make_dir, open, read, read_dir,
    remove, rename, seek, set_readonly, symlink, temp_dir, writable, write, Folder, DRIVES, SEP,
};
pub use whole::{drain, write_all};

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
pub fn info(path: &str, follow: bool) -> Result<Info, Error> {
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

extern "C" {
    pub fn opendir(path: *const u8) -> *mut u8;
    pub fn readdir(dir: *mut u8) -> *const u8;
}

pub const NAME: usize = 9;
pub const TYPE: usize = 8;
pub const DIR: u8 = 3;
pub const REG: u8 = 4;
pub const LNK: u8 = 7;
