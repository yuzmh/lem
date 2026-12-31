// What depends on the system. `host` is the folder for the one of this build. All others have the
// same functions in theirs, so no other module asks which system it is.

use alloc::{fmt, Str};
use core::{fmt::Write, utf8};

#[when(unix)]
pub use unix as host;

#[when(os == "windows")]
pub use windows as host;

#[when(os == "wasi")]
pub use wasi as host;

extern "C" {
    fn strlen(text: *const u8) -> usize;
}

// The number that the system has for a reason. It prints as the text of the system.
#[derive(Clone, Copy, Equal)]
pub struct Error(i32);

impl Error {
    pub const MISSING: Error = Error(host::MISSING);
    // A signal came between, so the same can be tried again.
    pub const AGAIN: Error = Error(host::AGAIN);
    pub const DENIED: Error = Error(host::DENIED);
    pub const EXISTS: Error = Error(host::EXISTS);
    pub const INVALID: Error = Error(host::INVALID);

    pub const fn new(code: i32) -> Self {
        Self(code)
    }

    // Why the last function of C failed.
    pub fn last() -> Self {
        #[unsafe(mem, ffi)]
        Self(host::place().read())
    }

    pub const fn code(&self) -> i32 {
        self.0
    }
}

impl Debug for Error {
    fn debug<W: Write>(&self, to: &mut W) {
        to.write(&*host::message(self.0));
    }
}

// What a path leads to. `Other` is a device, a pipe or a socket.
#[derive(Clone, Copy, Equal, Debug)]
pub enum Kind {
    File,
    Folder,
    Link,
    Other,
}

// What the system knows of a file or a folder. Times are nanoseconds since 1970.
#[derive(Clone, Copy)]
pub struct Info {
    pub size: u64,
    pub modified: u64,
    pub accessed: u64,
    pub kind: Kind,
    pub writable: bool,
    // Only systems like Unix have these: the permissions, and where the file is.
    mode: u32,
    dev: u64,
    ino: u64,
}

// What a file is opened for: to read, to write anew or behind what is there, or to make one that
// was not there, which only its owner can read.
#[derive(Clone, Copy, Equal)]
pub enum How {
    Read,
    Create,
    Append,
    New,
}

// `text` with a zero behind it. One inside would hide the rest from C.
pub fn ended(text: &str) -> Result<Str, Error> {
    if text.bytes().has(&0) {
        return Err(Error::INVALID);
    }

    let mut all = Str::with(text.len() + 1);

    all += text;
    all += "\0";
    Ok(all)
}

// A copy of the text of C at `from`.
#[unsafe(mem)]
pub fn copied(from: *const u8) -> Str {
    #[unsafe(mem, ffi)]
    Str::lossy(__slice(from, strlen(from)))
}

// What a function of C returned, or why it failed if that is below zero.
pub fn checked<T>(result: T) -> Result<T, Error> {
    if result < 0 { Err(Error::last()) } else { Ok(result) }
}

// The same for what works again after a signal.
pub fn again<T, F: fn() -> T>(f: F) -> Result<T, Error> {
    loop {
        let result = checked(f());

        if result.ok() || Error::last() != Error::AGAIN {
            return result;
        }
    }
}

// A path in the folder for files that do not stay, where `make` has made something that was not
// there.
pub fn unused<F: fn(&str) -> Result<(), Error>>(make: F) -> Result<Str, Error> {
    let mut n = time::now();

    for i in 0..100 {
        let dir = host::file::temp_dir();
        let sep = if dir.ends(host::file::SEP) || dir.ends("/") { "" } else { host::file::SEP };
        let path = fmt!(&*dir, sep, "lem-", n);

        match make(&path) {
            Ok(_) => return Ok(path),
            Err(why) if why == Error::EXISTS => n = n *% 6364136223846793005 +% 1,
            Err(why) => return Err(why),
        }
    }

    Err(Error::EXISTS)
}
