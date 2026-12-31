// Files and folders.

#![when(os == "windows")]

use alloc::{Str, Vec};
use core::ptr;
use c::checked;
use windows::error::{done, last, GetLastError};
use windows::wide::{from_wide, until_zero, wide};

pub use info::{How, Info, Kind};
pub use whole::{drain, write_all};

extern "C" {
    fn _wopen(path: *const u16, flags: i32, ...) -> i32;
    fn _read(file: i32, to: *mut u8, size: u32) -> i32;
    fn _write(file: i32, from: *const u8, size: u32) -> i32;
    fn _close(file: i32) -> i32;
    fn _lseeki64(file: i32, at: i64, from: i32) -> i64;
    fn _setmode(file: i32, mode: i32) -> i32;
    fn _wunlink(path: *const u16) -> i32;
    fn _waccess(path: *const u16, how: i32) -> i32;

    fn MoveFileExW(from: *const u16, to: *const u16, flags: u32) -> i32;
    fn CopyFileW(from: *const u16, to: *const u16, keep: i32) -> i32;
    fn GetFileAttributesW(path: *const u16) -> u32;
    fn SetFileAttributesW(path: *const u16, attributes: u32) -> i32;
    fn GetFileAttributesExW(path: *const u16, level: i32, to: *mut Attributes) -> i32;
    fn GetTempPathW(room: u32, to: *mut u16) -> u32;
}

// The attributes of files.
const READONLY: u32 = 1;
const FOLDER: u32 = 0x10;
const REPARSE: u32 = 0x400;
const NONE: u32 = 0xffffffff;

#[repr(c)]
struct Attributes {
    attributes: u32,
    ctime: (u32, u32),
    atime: (u32, u32),
    mtime: (u32, u32),
    size: (u32, u32),
}

pub fn open(path: &str, how: How) -> Result<i32, Error> {
    let path = wide(path)?;
    // `_O_BINARY` and `_O_NOINHERIT`.
    let flags: i32 = 0x8080
        | match how {
            How::Read => 0,
            How::Create => 0x301,
            How::Append => 0x109,
            How::New => 0x501,
        };

    checked(#[unsafe(ffi)] _wopen(&path[0] as *const u16, flags, 0x180i32))
}

pub fn read(file: i32, to: &mut [u8]) -> Result<usize, Error> {
    let size = to.len().min(1 << 30) as u32;

    Ok(checked(#[unsafe(ffi)] _read(file, to as *mut u8, size))? as usize)
}

pub fn write(file: i32, from: &[u8]) -> Result<usize, Error> {
    let size = from.len().min(1 << 30) as u32;

    Ok(checked(#[unsafe(ffi)] _write(file, from as *const u8, size))? as usize)
}

pub fn close(file: i32) {
    #[unsafe(ffi)]
    _close(file);
}

pub fn seek(file: i32, at: i64, from: i32) -> Result<u64, Error> {
    Ok(checked(#[unsafe(ffi)] _lseeki64(file, at, from))? as u64)
}

// The input of the program, whose bytes come as they are from now on.
pub fn input() -> i32 {
    #[unsafe(ffi)]
    _setmode(0, 0x8000);
    0
}

// Removes a file, a link or an empty folder, also one that can only be read.
pub fn remove(path: &str) -> Result<(), Error> {
    let path = wide(path)?;
    let at = &path[0] as *const u16;

    #[unsafe(ffi)]
    {
        let attributes = GetFileAttributesW(at);

        if attributes == NONE {
            return Err(last());
        }

        if attributes & READONLY != 0 {
            SetFileAttributesW(at, attributes & !READONLY);
        }

        // Links to folders are removed as folders are, without what they lead to.
        checked(if attributes & FOLDER != 0 { _wrmdir(at) } else { _wunlink(at) })?;
    }

    Ok(())
}

pub fn rename(from: &str, to: &str) -> Result<(), Error> {
    let from = wide(from)?;
    let to = wide(to)?;

    // `MOVEFILE_REPLACE_EXISTING` and `MOVEFILE_COPY_ALLOWED`.
    done(#[unsafe(ffi)] MoveFileExW(&from[0] as *const u16, &to[0] as *const u16, 3))
}

pub fn exists(path: &str) -> bool {
    match wide(path) {
        Ok(path) => #[unsafe(ffi)] _waccess(&path[0] as *const u16, 0) == 0,
        Err(_) => false,
    }
}

pub fn copy(from: &str, to: &str) -> Result<(), Error> {
    let from = wide(from)?;
    let to = wide(to)?;

    done(#[unsafe(ffi)] CopyFileW(&from[0] as *const u16, &to[0] as *const u16, 0))
}

// A time of Windows counts parts of 100 nanoseconds since the year 1601.
fn nanos(time: (u32, u32)) -> u64 {
    let parts = (time.1 as u64) << 32 | time.0 as u64;

    parts.max(116444736000000000) *% 100 -% 116444736000000000u64 *% 100
}

// What the system knows of a file. With `follow`, a link stands for what it leads to.
pub fn info(path: &str, follow: bool) -> Result<Info, Error> {
    let c = wide(path)?;
    let mut x = Attributes {
        attributes: 0,
        ctime: (0, 0),
        atime: (0, 0),
        mtime: (0, 0),
        size: (0, 0),
    };

    done(
        #[unsafe(ffi)]
        GetFileAttributesExW(&c[0] as *const u16, 0, &mut x as *mut Attributes),
    )?;

    let mut kind = if x.attributes & FOLDER != 0 { Kind::Folder } else { Kind::File };

    // Not all reparse points are links, only those that stand for another name.
    if x.attributes & REPARSE != 0 && !follow && found(&c)?.tag & 0x20000000 != 0 {
        kind = Kind::Link;
    }

    Ok(Info {
        size: (x.size.0 as u64) << 32 | x.size.1 as u64,
        modified: nanos(x.mtime),
        accessed: nanos(x.atime),
        kind,
        writable: kind == Kind::Folder || x.attributes & READONLY == 0,
        mode: 0,
        dev: 0,
        ino: 0,
    })
}

extern "C" {
    fn CreateHardLinkW(path: *const u16, from: *const u16, how: *const u8) -> i32;
    fn CreateSymbolicLinkW(path: *const u16, target: *const u16, flags: u32) -> u8;
}

pub fn link(from: &str, to: &str) -> Result<(), Error> {
    let from = wide(from)?;
    let to = wide(to)?;

    done(
        #[unsafe(ffi)]
        CreateHardLinkW(&to[0] as *const u16, &from[0] as *const u16, ptr::null::<u8>()),
    )
}

// Windows asks whether a link is to a folder, and only lets some users make one: those with the
// rights of an administrator, or with the mode for developers.
pub fn symlink(target: &str, path: &str) -> Result<(), Error> {
    let folder = match info(target, true) {
        Ok(x) => x.kind == Kind::Folder,
        Err(_) => false,
    };
    let target = wide(target)?;
    let path = wide(path)?;

    // `SYMBOLIC_LINK_FLAG_ALLOW_UNPRIVILEGED_CREATE` and that for folders.
    let made = #[unsafe(ffi)]
    CreateSymbolicLinkW(&path[0] as *const u16, &target[0] as *const u16, 2 | folder as u32);

    done(made as i32)
}

pub fn set_readonly(path: &str, readonly: bool) -> Result<(), Error> {
    let path = wide(path)?;
    let at = &path[0] as *const u16;

    #[unsafe(ffi)]
    {
        let old = GetFileAttributesW(at);

        if old == NONE {
            return Err(last());
        }

        let new = if readonly { old | READONLY } else { old & !READONLY };

        done(SetFileAttributesW(at, new))
    }
}

pub fn temp_dir() -> Str {
    let mut to = [0u16; 512];
    let n = #[unsafe(ffi)]
    GetTempPathW(512, &mut to as *mut u16);

    from_wide(&to[..(n as usize).min(511)])
}

pub const SEP: &str = "\\";
pub const DRIVES: bool = true;

pub const fn issep(c: u8) -> bool {
    c == '/' || c == '\\'
}

extern "C" {
    fn _wmkdir(path: *const u16) -> i32;
    fn _wrmdir(path: *const u16) -> i32;
    fn _wchdir(path: *const u16) -> i32;
    fn _wfullpath(to: *mut u16, path: *const u16, room: usize) -> *mut u16;
    fn free(at: *mut u16);

    fn FindFirstFileW(path: *const u16, to: *mut Found) -> isize;
    fn FindNextFileW(search: isize, to: *mut Found) -> i32;
    fn FindClose(search: isize) -> i32;
}

#[repr(c)]
struct Found {
    attributes: u32,
    times: [u32; 6],
    size: (u32, u32),
    tag: u32,
    reserved: u32,
    name: [u16; 260],
    short: [u16; 14],
}

fn blank() -> Found {
    Found {
        attributes: 0,
        times: [0; 6],
        size: (0, 0),
        tag: 0,
        reserved: 0,
        name: [0; 260],
        short: [0; 14],
    }
}

// What the search for one name finds.
fn found(path: &[u16]) -> Result<Found, Error> {
    let mut x = blank();
    let search = #[unsafe(ffi)]
    FindFirstFileW(&path[0] as *const u16, &mut x as *mut Found);

    if search == -1 {
        return Err(last());
    }

    #[unsafe(ffi)]
    FindClose(search);
    Ok(x)
}

pub fn make_dir(path: &str, private: bool) -> Result<(), Error> {
    let path = wide(path)?;

    checked(#[unsafe(ffi)] _wmkdir(&path[0] as *const u16))?;
    Ok(())
}

// A folder that is being read. The next entry is read before it is asked for.
pub struct Folder {
    search: isize,
    next: Found,
    more: bool,
}

pub fn read_dir(path: &str) -> Result<Folder, Error> {
    let mut all = Str::from(path);

    if !path.empty() && !issep(path.bytes()[path.len() - 1]) && !path.ends(":") {
        all += SEP;
    }

    all += "*";

    let all = wide(&all)?;
    let mut next = blank();
    let search = #[unsafe(ffi)]
    FindFirstFileW(&all[0] as *const u16, &mut next as *mut Found);

    if search == -1 {
        let why = #[unsafe(ffi)]
        GetLastError();

        // A drive with nothing on it has not even `.` in its root.
        return if why == 2 {
            Ok(Folder { search, next, more: false })
        } else {
            Err(last())
        };
    }

    Ok(Folder { search, next, more: true })
}

impl Folder {
    // The next name in it with what it is, but never `.` or `..`.
    pub fn next(&mut self) -> Result<Option<(Str, Kind)>, Error> {
        while self.more {
            let n = self.next.name.pos(|c| *c == 0).or(260);
            let name = from_wide(&self.next.name[..n]);
            let kind = if self.next.attributes & REPARSE != 0 && self.next.tag & 0x20000000 != 0 {
                Kind::Link
            } else if self.next.attributes & FOLDER != 0 {
                Kind::Folder
            } else {
                Kind::File
            };

            self.more = #[unsafe(ffi)]
            FindNextFileW(self.search, &mut self.next as *mut Found) != 0;

            // `ERROR_NO_MORE_FILES` is the only good end.
            if !self.more {
                let why = #[unsafe(ffi)]
                GetLastError();

                if why != 18 {
                    return Err(last());
                }
            }

            if &*name != "." && &*name != ".." {
                return Ok(Some((name, kind)));
            }
        }

        Ok(None)
    }
}

impl Drop for Folder {
    fn drop(&mut self) {
        #[unsafe(ffi)]
        if self.search != -1 {
            FindClose(self.search);
        }
    }
}

// The path from the root, without `.` and `..`, and with the drive.
pub fn absolute(path: &str) -> Result<Str, Error> {
    let path = wide(if path.empty() { "." } else { path })?;
    let at = #[unsafe(ffi)]
    _wfullpath(ptr::null_mut::<u16>(), &path[0] as *const u16, 0);

    if at as usize == 0 {
        return Err(Error::last());
    }

    #[unsafe(mem, ffi)]
    {
        let all = from_wide(until_zero(at as *const u16));

        free(at);
        Ok(all)
    }
}

pub fn here() -> Result<Str, Error> {
    absolute(".")
}

pub fn go(path: &str) -> Result<(), Error> {
    let path = wide(path)?;

    checked(#[unsafe(ffi)] _wchdir(&path[0] as *const u16))?;
    Ok(())
}
