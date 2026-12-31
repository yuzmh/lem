// Files and folders of systems like Unix and of WebAssembly. Their numbers and names that differ
// are in their own files.

#![when(unix || os == "wasi")]

use alloc::{Str, Vec};
use c::{again, checked, copied, ended};
use info::{How, Kind};
use posix::env;

#[when(unix)]
use unix::{error as native, file as at};

#[when(os == "wasi")]
use wasi::{error as native, file as at};

extern "C" {
    #[name("close")]
    fn closed(file: i32) -> i32;
    fn mkdir(path: *const u8, mode: u32) -> i32;
    fn closedir(dir: *mut u8) -> i32;
    fn access(path: *const u8, how: i32) -> i32;
    fn getcwd(to: *mut u8, size: usize) -> *const u8;
    fn chdir(path: *const u8) -> i32;

    #[name("read")]
    fn get(file: i32, to: *mut u8, size: usize) -> isize;

    #[name("write")]
    fn give(file: i32, from: *const u8, size: usize) -> isize;

    // It also removes an empty folder.
    #[name("remove")]
    fn gone(path: *const u8) -> i32;

    #[name("rename")]
    fn moved(from: *const u8, to: *const u8) -> i32;

    #[name("link")]
    fn linked(from: *const u8, to: *const u8) -> i32;

    #[name("symlink")]
    fn pointed(target: *const u8, path: *const u8) -> i32;

    fn chmod(path: *const u8, mode: u32) -> i32;
}

pub fn open(path: &str, how: How) -> Result<i32, Error> {
    let path = ended(path)?;
    let mode: i32 = if how == How::New { 0x180 } else { 0x1b6 };

    again(|| #[unsafe(ffi)] at::open_at(path.bytes() as *const u8, at::flags(how), mode))
}

// Reads what there is, up to `to.len()` bytes. 0 means the end.
pub fn read(file: i32, to: &mut [u8]) -> Result<usize, Error> {
    Ok(again(|| #[unsafe(ffi)] get(file, to as *mut u8, to.len()))? as usize)
}

// Writes some of `from`, and returns how many bytes.
pub fn write(file: i32, from: &[u8]) -> Result<usize, Error> {
    Ok(again(|| #[unsafe(ffi)] give(file, from as *const u8, from.len()))? as usize)
}

pub fn close(file: i32) {
    #[unsafe(ffi)]
    closed(file);
}

// Goes to `at` from the start (0), from where it is (1), or from the end (2).
pub fn seek(file: i32, at: i64, from: i32) -> Result<u64, Error> {
    Ok(checked(#[unsafe(ffi)] at::lseek(file, at, from))? as u64)
}

pub fn input() -> i32 {
    0
}

// Removes a file, a link or an empty folder.
pub fn remove(path: &str) -> Result<(), Error> {
    let path = ended(path)?;

    checked(#[unsafe(ffi)] gone(path.bytes() as *const u8))?;
    Ok(())
}

pub fn rename(from: &str, to: &str) -> Result<(), Error> {
    let from = ended(from)?;
    let to = ended(to)?;

    checked(#[unsafe(ffi)] moved(from.bytes() as *const u8, to.bytes() as *const u8))?;
    Ok(())
}

// Gives the file `from` a second name, `to`. Both are the same file then.
pub fn link(from: &str, to: &str) -> Result<(), Error> {
    let from = ended(from)?;
    let to = ended(to)?;

    checked(#[unsafe(ffi)] linked(from.bytes() as *const u8, to.bytes() as *const u8))?;
    Ok(())
}

// Makes a link at `path` that leads to `target`, a path as it is read from the folder of the link.
pub fn symlink(target: &str, path: &str) -> Result<(), Error> {
    let target = ended(target)?;
    let path = ended(path)?;

    checked(#[unsafe(ffi)] pointed(target.bytes() as *const u8, path.bytes() as *const u8))?;
    Ok(())
}

// Takes the permissions to write away, or gives them back to the owner.
pub fn set_readonly(path: &str, readonly: bool) -> Result<(), Error> {
    let mode = at::info(path, true)?.mode;
    let mode = if readonly { mode & !0x92 } else { mode | 0x80 };
    let path = ended(path)?;

    checked(#[unsafe(ffi)] chmod(path.bytes() as *const u8, mode))?;
    Ok(())
}

pub fn exists(path: &str) -> bool {
    match ended(path) {
        Ok(path) => #[unsafe(ffi)] access(path.bytes() as *const u8, 0) == 0,
        Err(_) => false,
    }
}

pub fn writable(path: &str) -> bool {
    match ended(path) {
        Ok(path) => #[unsafe(ffi)] access(path.bytes() as *const u8, 2) == 0,
        Err(_) => false,
    }
}

// A file that is closed at its end.
struct Open(i32);

impl Drop for Open {
    fn drop(&mut self) {
        close(self.0);
    }
}

pub fn copy(from: &str, to: &str) -> Result<(), Error> {
    let source = at::info(from, true)?;

    // Emptying a file before it is read would lose it.
    if let Ok(x) = at::info(to, true) {
        if x.dev == source.dev && x.ino == source.ino {
            return Err(Error::INVALID);
        }
    }

    let from = Open(open(from, How::Read)?);
    let to = Open(open(to, How::Create)?);
    let mut part = Vec::repeat(0u8, 131072);

    at::keep_mode(to.0, source.mode);

    loop {
        let n = read(from.0, &mut part)?;
        let mut at = 0usize;

        if n == 0 {
            return Ok(());
        }

        while at < n {
            at += write(to.0, &part[at..n])?;
        }
    }
}

// The folder for files that do not stay.
pub fn temp_dir() -> Str {
    env::var("TMPDIR").filter(|x| !x.empty()).or_else(|| Str::from(at::TEMP))
}

// Folders.

pub const SEP: &str = "/";
pub const DRIVES: bool = false;

pub const fn issep(c: u8) -> bool {
    c == '/'
}

pub fn make_dir(path: &str, private: bool) -> Result<(), Error> {
    let path = ended(path)?;
    let mode: u32 = if private { 0x1c0 } else { 0x1ff };

    checked(#[unsafe(ffi)] mkdir(path.bytes() as *const u8, mode))?;
    Ok(())
}

// A folder that is being read.
pub struct Folder {
    dir: *mut u8,
    path: Str,
}

pub fn read_dir(path: &str) -> Result<Folder, Error> {
    let c = ended(path)?;
    let dir = #[unsafe(ffi)] at::opendir(c.bytes() as *const u8);

    if dir as usize == 0 {
        return Err(Error::last());
    }

    Ok(Folder { dir, path: Str::from(path) })
}

impl Folder {
    // The next name in it with what it is, but never `.` or `..`.
    pub fn next(&mut self) -> Result<Option<(Str, Kind)>, Error> {
        loop {
            #[unsafe(mem, ffi)]
            {
                // Only the number tells an error from the end.
                *(native::place() as *mut i32) = 0;

                let entry = at::readdir(self.dir);

                if entry as usize == 0 {
                    let why = Error::last();

                    return if why.code() == 0 { Ok(None) } else { Err(why) };
                }

                let name = copied(entry.at(at::NAME));

                if &*name == "." || &*name == ".." {
                    continue;
                }

                // Some file systems do not say what a name is.
                let code = if at::TYPE == 0 { 0u8 } else { *entry.at(at::TYPE) };

                let kind = if code == at::DIR {
                    Kind::Folder
                } else if code == at::REG {
                    Kind::File
                } else if code == at::LNK {
                    Kind::Link
                } else if code != 0 {
                    Kind::Other
                } else {
                    let mut full = self.path.clone();

                    full += "/";
                    full += &name;
                    at::info(&full, false)?.kind
                };

                return Ok(Some((name, kind)));
            }
        }
    }
}

impl Drop for Folder {
    fn drop(&mut self) {
        #[unsafe(ffi)]
        closedir(self.dir);
    }
}

pub fn here() -> Result<Str, Error> {
    let mut to = Vec::repeat(0u8, 256);

    loop {
        let at = #[unsafe(ffi)] getcwd(&mut to[0] as *mut u8, to.len());

        if at as usize != 0 {
            return Ok(#[unsafe(mem)] copied(at));
        }

        // `ERANGE`: the name is longer.
        if Error::last().code() != native::RANGE {
            return Err(Error::last());
        }

        to = Vec::repeat(0u8, to.len() * 2);
    }
}

pub fn go(path: &str) -> Result<(), Error> {
    let path = ended(path)?;

    checked(#[unsafe(ffi)] chdir(path.bytes() as *const u8))?;
    Ok(())
}

// The path from the root, which may still have `.` and `..`.
pub fn absolute(path: &str) -> Result<Str, Error> {
    if path.starts("/") {
        return Ok(Str::from(path));
    }

    let mut all = here()?;

    all += "/";
    all += path;
    Ok(all)
}
