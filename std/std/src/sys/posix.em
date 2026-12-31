// What systems like Unix and WebAssembly have alike. Their numbers and names that differ are in
// their own files.

use alloc::{Str, Vec};
use core::ptr;
use sys::{checked, copied, ended, host, Error, How, Kind};

extern "C" {
    fn strerror(code: i32) -> *const u8;
    fn close(file: i32) -> i32;
    fn mkdir(path: *const u8, mode: u32) -> i32;
    fn closedir(dir: *mut u8) -> i32;
    fn access(path: *const u8, how: i32) -> i32;
    fn getcwd(to: *mut u8, size: usize) -> *const u8;
    fn chdir(path: *const u8) -> i32;
    fn getenv(name: *const u8) -> *const u8;
    fn setenv(name: *const u8, value: *const u8, over: i32) -> i32;

    #[name("read")]
    fn get(file: i32, to: *mut u8, size: usize) -> isize;

    #[name("write")]
    fn give(file: i32, from: *const u8, size: usize) -> isize;

    // It also removes an empty folder.
    #[name("remove")]
    fn gone(path: *const u8) -> i32;

    #[name("rename")]
    fn moved(from: *const u8, to: *const u8) -> i32;
}

// Errors.

pub fn message(code: i32) -> Str {
    #[unsafe(mem, ffi)]
    copied(strerror(code))
}

// Files.

pub fn open(path: &str, how: How) -> Result<i32, Error> {
    let path = ended(path)?;
    let mode: i32 = if how == How::New { 0x180 } else { 0x1b6 };

    sys::again(|| #[unsafe(ffi)] host::open_at(path.bytes() as *const u8, host::flags(how), mode))
}

// Reads what there is, up to `to.len()` bytes. 0 means the end.
pub fn read(file: i32, to: &mut [u8]) -> Result<usize, Error> {
    Ok(sys::again(|| #[unsafe(ffi)] get(file, to as *mut u8, to.len()))? as usize)
}

// Writes some of `from`, and returns how many bytes.
pub fn write(file: i32, from: &[u8]) -> Result<usize, Error> {
    Ok(sys::again(|| #[unsafe(ffi)] give(file, from as *const u8, from.len()))? as usize)
}

pub fn shut(file: i32) {
    #[unsafe(ffi)]
    close(file);
}

// Goes to `at` from the start (0), from where it is (1), or from the end (2).
pub fn seek(file: i32, at: i64, from: i32) -> Result<u64, Error> {
    Ok(checked(#[unsafe(ffi)] host::lseek(file, at, from))? as u64)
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
        shut(self.0);
    }
}

pub fn copy(from: &str, to: &str) -> Result<(), Error> {
    let source = host::stat(from, true)?;

    // Emptying a file before it is read would lose it.
    if let Ok(x) = host::stat(to, true) {
        if x.dev == source.dev && x.ino == source.ino {
            return Err(Error::INVALID);
        }
    }

    let from = Open(open(from, How::Read)?);
    let to = Open(open(to, How::Create)?);
    let mut part = Vec::repeat(0u8, 131072);

    host::keep_mode(to.0, source.mode);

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
    var("TMPDIR").filter(|x| !x.empty()).or_else(|| Str::from(host::TEMP))
}

// Folders.

pub const SEP: &str = "/";
pub const DRIVES: bool = false;

pub const fn issep(c: u8) -> bool {
    c == '/'
}

pub fn make(path: &str, private: bool) -> Result<(), Error> {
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

pub fn opened(path: &str) -> Result<Folder, Error> {
    let c = ended(path)?;
    let dir = #[unsafe(ffi)] host::opendir(c.bytes() as *const u8);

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
                *(host::place() as *mut i32) = 0;

                let entry = host::readdir(self.dir);

                if entry as usize == 0 {
                    let why = Error::last();

                    return if why.code() == 0 { Ok(None) } else { Err(why) };
                }

                let name = copied(entry.at(host::NAME));

                if &*name == "." || &*name == ".." {
                    continue;
                }

                // Some file systems do not say what a name is.
                let code = if host::TYPE == 0 { 0u8 } else { *entry.at(host::TYPE) };

                let kind = if code == host::DIR {
                    Kind::Folder
                } else if code == host::REG {
                    Kind::File
                } else if code == host::LNK {
                    Kind::Link
                } else if code != 0 {
                    Kind::Other
                } else {
                    let mut full = self.path.clone();

                    full += "/";
                    full += &name;
                    host::stat(&full, false)?.kind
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
        if Error::last().code() != host::RANGE {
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

// The environment.

// `at` is where the start of the program has put the words.
pub fn args(at: usize) -> Vec<Str> {
    let mut all = Vec::new();
    let mut at = at as *const *const u8;

    #[unsafe(mem)]
    while at as usize != 0 && at.read() as usize != 0 {
        all.push(copied(at.read()));
        at = at.at(1);
    }

    all
}

pub fn var(name: &str) -> Option<Str> {
    let name = ended(name).value()?;

    #[unsafe(mem, ffi)]
    {
        let value = getenv(name.bytes() as *const u8);

        if value as usize == 0 { None } else { Some(copied(value)) }
    }
}

#[unsafe(mem)]
pub fn set(name: &str, value: &str) -> Result<(), Error> {
    let name = ended(name)?;
    let value = ended(value)?;

    checked(
        #[unsafe(ffi)]
        setenv(name.bytes() as *const u8, value.bytes() as *const u8, 1),
    )?;
    Ok(())
}

pub fn vars() -> Vec<(Str, Str)> {
    let mut all = Vec::new();
    let mut at = #[unsafe(mem, ffi)] host::environ().read();

    #[unsafe(mem)]
    while at as usize != 0 && at.read() as usize != 0 {
        let both = copied(at.read());

        if let Some(i) = both.bytes().find(&'=') {
            all.push((Str::from(both.sub(0, i)), Str::from(both.sub(i + 1, both.len()))));
        }

        at = at.at(1);
    }

    all
}

pub fn home() -> Option<Str> {
    var("HOME")
}
