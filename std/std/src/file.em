// Files: read or written as a whole, or step by step as a `File`.

use alloc::{Str, Vec};
use core::fmt::Write;
use io::{Buffered, Stream};
use os::{file as native, Error};

pub use os::file::{copy, exists, link, remove, rename, set_readonly, symlink, Info, Kind};

// The number that the system has for an open file.
pub struct Handle {
    at: i32,
    // The input of the program stays open.
    owned: bool,
}

impl Stream for Handle {
    #[inline]
    fn read(&mut self, to: &mut [u8]) -> Result<usize, Error> {
        native::read(self.at, to)
    }

    #[inline]
    fn write_some(&mut self, from: &[u8]) -> Result<usize, Error> {
        native::write(self.at, from)
    }

    fn back(&mut self, n: usize) -> bool {
        native::seek(self.at, 0 - n as i64, 1).ok()
    }
}

impl Drop for Handle {
    fn drop(&mut self) {
        if self.owned {
            native::close(self.at);
        }
    }
}

// A file that is read or written step by step. It is `Buffered`, so it has `line`, `rest`, `fill`,
// `put` and `flush`, and `write!` works on it.
pub struct File {
    all: Buffered<Handle>,
}

impl Deref for File {
    #[inline]
    fn deref(&self) -> &Buffered<Handle> {
        &self.all
    }
}

impl DerefMut for File {
    #[inline]
    fn deref_mut(&mut self) -> &mut Buffered<Handle> {
        &mut self.all
    }
}

impl File {
    fn of(at: i32, owned: bool) -> Self {
        Self { all: Buffered::new(Handle { at, owned }) }
    }

    fn with(path: &str, how: native::How) -> Result<Self, Error> {
        Ok(Self::of(native::open(path, how)?, true))
    }

    // Opens a file to read it.
    pub fn open(path: &str) -> Result<Self, Error> {
        Self::with(path, native::How::Read)
    }

    // Opens an empty file to write it. What it had is gone.
    pub fn create(path: &str) -> Result<Self, Error> {
        Self::with(path, native::How::Create)
    }

    // Opens a file to write behind what it has.
    pub fn append(path: &str) -> Result<Self, Error> {
        Self::with(path, native::How::Append)
    }

    // What is typed, or what another program sends. It is read ahead, so keep one for as long as
    // the program reads it.
    pub fn input() -> Self {
        Self::of(native::input(), false)
    }

    // Goes to the byte `at`.
    pub fn seek(&mut self, at: usize) -> Result<(), Error> {
        self.all.reset()?;
        native::seek(self.all.stream().at, at as i64, 0)?;
        Ok(())
    }

    // The bytes of the file.
    pub fn size(&mut self) -> Result<usize, Error> {
        self.all.flush()?;

        let file = self.all.stream().at;
        let at = native::seek(file, 0, 1)?;
        let size = native::seek(file, 0, 2)?;

        native::seek(file, at as i64, 0)?;
        Ok(size as usize)
    }
}

// For `write!`. `flush` tells whether all went well.
impl Write for File {
    #[inline]
    fn write(&mut self, text: &str) {
        self.all.write(text);
    }
}

// The bytes of a whole file.
pub fn read(path: &str) -> Result<Vec<u8>, Error> {
    let file = native::open(path, native::How::Read)?;
    let mut all = Vec::new();
    let result = native::drain(file, &mut all);

    native::close(file);
    result.map(|_| all)
}

// The text of a whole file, which has to be UTF-8.
pub fn text(path: &str) -> Result<Str, Error> {
    match Str::check(read(path)?) {
        Some(text) => Ok(text),
        None => Err(Error::INVALID),
    }
}

// The lines of a file, without their ends. An error is the last thing it gives.
pub fn lines(path: &str) -> impl Iter<Result<Str, Error>> {
    match File::open(path) {
        Ok(mut file) => loop {
            match file.line() {
                Ok(Some(line)) => yield Ok(Str::from(line)),
                Ok(None) => return,
                Err(why) => {
                    yield Err(why);
                    return;
                },
            }
        },
        Err(why) => yield Err(why),
    }
}

fn whole(path: &str, bytes: &[u8], how: native::How) -> Result<(), Error> {
    let file = native::open(path, how)?;
    let result = native::write_all(file, bytes);

    native::close(file);
    result
}

// Makes a file with these bytes, in place of one that was there.
pub fn write(path: &str, bytes: &[u8]) -> Result<(), Error> {
    whole(path, bytes, native::How::Create)
}

// Adds bytes behind what a file has, and makes it if there is none.
pub fn append(path: &str, bytes: &[u8]) -> Result<(), Error> {
    whole(path, bytes, native::How::Append)
}

// What is known of a file or a folder. A link is told of itself, not of what it leads to.
pub fn info(path: &str) -> Result<Info, Error> {
    native::info(path, false)
}

// A new empty file that only its owner can read, which is removed at its end.
pub struct Temp {
    path: Str,
}

impl Deref for Temp {
    fn deref(&self) -> &str {
        &self.path
    }
}

impl Drop for Temp {
    fn drop(&mut self) {
        let _ = native::remove(&self.path);
    }
}

pub fn temp() -> Result<Temp, Error> {
    Ok(Temp { path: os::temp::new_file()? })
}
