// Files and folders.

#![when(unix)]

use c::{checked, ended};
use info::SEC;

pub use info::{How, Info, Kind};
pub use posix::file::{
    absolute, close, copy, exists, go, here, input, issep, link, make_dir, open, read, read_dir,
    remove, rename, seek, set_readonly, symlink, temp_dir, writable, write, Folder, DRIVES, SEP,
};
pub use whole::{drain, write_all};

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
pub const FLAGS: [i32; 6] = [1, 0x40, 0x400, 0x80, 0x200, 0x80000];

#[when(os == "linux" && (arch == "mips" || arch == "mipsel" || arch == "mips64"
    || arch == "mips64el"))]
pub const FLAGS: [i32; 6] = [1, 0x100, 8, 0x400, 0x200, 0x80000];

#[when(os == "linux" && (arch == "sparc" || arch == "sparc64"))]
pub const FLAGS: [i32; 6] = [1, 0x200, 8, 0x800, 0x400, 0x400000];

#[when(apple)]
pub const FLAGS: [i32; 6] = [1, 0x200, 8, 0x800, 0x400, 0x1000000];

#[when(os == "freebsd")]
pub const FLAGS: [i32; 6] = [1, 0x200, 8, 0x800, 0x400, 0x100000];

#[when(os == "netbsd")]
pub const FLAGS: [i32; 6] = [1, 0x200, 8, 0x800, 0x400, 0x400000];

#[when(os == "openbsd")]
pub const FLAGS: [i32; 6] = [1, 0x200, 8, 0x800, 0x400, 0x10000];

#[when(os == "dragonfly")]
pub const FLAGS: [i32; 6] = [1, 0x200, 8, 0x800, 0x400, 0x20000];

#[when(os == "solaris")]
pub const FLAGS: [i32; 6] = [1, 0x100, 8, 0x400, 0x200, 0x800000];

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
pub fn info(path: &str, follow: bool) -> Result<Info, Error> {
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
