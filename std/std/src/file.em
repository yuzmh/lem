// Files, which the library for C reads and writes in large parts, and folders.

use alloc::{Str, Vec};
use core::{fmt::Write, ptr, utf8};
use sys::{checked, copied, ended, Error};

extern "C" {
    fn fopen(path: *const u8, how: *const u8) -> *mut u8;
    fn fclose(file: *mut u8) -> i32;
    fn fread(to: *mut u8, size: usize, n: usize, file: *mut u8) -> usize;
    fn fwrite(from: *const u8, size: usize, n: usize, file: *mut u8) -> usize;
    fn fflush(file: *mut u8) -> i32;
    fn ferror(file: *mut u8) -> i32;
    fn fseeko(file: *mut u8, at: isize, from: i32) -> i32;
    fn ftello(file: *mut u8) -> isize;
    fn getline(line: *mut *mut u8, room: *mut usize, file: *mut u8) -> isize;
    fn free(at: *mut u8);
    fn mkdir(path: *const u8, mode: u32) -> i32;
    fn opendir(path: *const u8) -> *mut u8;
    fn closedir(dir: *mut u8) -> i32;

    // It also removes an empty folder.
    #[name("remove")]
    fn gone(path: *const u8) -> i32;

    #[when(!(apple && arch == "x86_64"))]
    fn readdir(dir: *mut u8) -> *const u8;

    #[when(apple && arch == "x86_64")]
    #[name("readdir$INODE64")]
    fn readdir(dir: *mut u8) -> *const u8;

    fn access(path: *const u8, how: i32) -> i32;

    #[name("rename")]
    fn moved(from: *const u8, to: *const u8) -> i32;

    #[when(apple || os == "freebsd" || os == "dragonfly")]
    #[name("__stdinp")]
    static stdin: *mut u8;

    #[when(!(apple || os == "freebsd" || os == "dragonfly"))]
    static stdin: *mut u8;
}

pub struct File {
    file: *mut u8,
    // The input of the program stays open.
    owned: bool,
    // The last line, in memory that `getline` takes from C.
    line: *mut u8,
    room: usize,
}

impl File {
    fn new(file: *mut u8, owned: bool) -> Self {
        Self { file, owned, line: ptr::null_mut::<u8>(), room: 0 }
    }

    fn with(path: &str, how: &str) -> Result<Self, Error> {
        let path = ended(path)?;
        let file = #[unsafe(ffi)]
        fopen(path.bytes() as *const u8, how as *const u8);

        if file as usize == 0 { Err(Error::last()) } else { Ok(Self::new(file, true)) }
    }

    // Opens a file to read it.
    pub fn open(path: &str) -> Result<Self, Error> {
        Self::with(path, "rbe\0")
    }

    // Opens an empty file to write it. What it had is gone.
    pub fn create(path: &str) -> Result<Self, Error> {
        Self::with(path, "wbe\0")
    }

    // Opens a file to write behind what it has.
    pub fn append(path: &str) -> Result<Self, Error> {
        Self::with(path, "abe\0")
    }

    // What is typed, or what another program sends.
    pub fn input() -> Self {
        #[unsafe(ffi)]
        Self::new(stdin, false)
    }

    // `x`, if nothing went wrong until now.
    fn fine<T>(&self, x: T) -> Result<T, Error> {
        #[unsafe(ffi)]
        if ferror(self.file) != 0 { Err(Error::last()) } else { Ok(x) }
    }

    // Reads up to `to.len()` bytes, and returns how many there were. Fewer are the last ones.
    pub fn read(&mut self, to: &mut [u8]) -> Result<usize, Error> {
        let n = #[unsafe(ffi)]
        fread(to as *mut u8, 1, to.len(), self.file);

        if n < to.len() { self.fine(n) } else { Ok(n) }
    }

    // All that is left.
    pub fn rest(&mut self) -> Result<Vec<u8>, Error> {
        let mut all = Vec::new();
        let mut part = [0u8; 16384];

        loop {
            let n = self.read(&mut part)?;

            all.extend(&part[..n]);

            if n < part.len() {
                return Ok(all);
            }
        }
    }

    // The next line without its end, or `None` behind the last one.
    pub fn line(&mut self) -> Result<Option<&str>, Error> {
        let n = #[unsafe(ffi)]
        getline(&mut self.line as *mut *mut u8, &mut self.room as *mut usize, self.file);

        if n < 0 {
            return self.fine(None);
        }

        let all = #[unsafe(mem)] __slice(self.line as *const u8, n as usize);
        let mut end = all.len();

        if all[end - 1] == '\n' {
            end -= 1;
        }

        if end > 0 && all[end - 1] == '\r' {
            end -= 1;
        }

        match utf8::check(&all[..end]) {
            Some(text) => Ok(Some(text)),
            None => Err(Error::INVALID),
        }
    }

    // Writes all of `bytes`.
    pub fn put(&mut self, bytes: &[u8]) -> Result<(), Error> {
        let n = #[unsafe(ffi)]
        fwrite(bytes as *const u8, 1, bytes.len(), self.file);

        if n < bytes.len() { Err(Error::last()) } else { Ok(()) }
    }

    // Sends what is still kept, and tells whether all until now was written.
    pub fn flush(&mut self) -> Result<(), Error> {
        checked(#[unsafe(ffi)] fflush(self.file))?;
        self.fine(())
    }

    // Goes to the byte `at`.
    pub fn seek(&mut self, at: usize) -> Result<(), Error> {
        checked(#[unsafe(ffi)] fseeko(self.file, at as isize, 0))?;
        Ok(())
    }

    // The bytes of the file.
    pub fn size(&mut self) -> Result<usize, Error> {
        #[unsafe(ffi)]
        {
            let at = ftello(self.file);

            checked(fseeko(self.file, 0, 2))?;

            let size = ftello(self.file);

            checked(fseeko(self.file, at, 0))?;
            Ok(size as usize)
        }
    }
}

// For `write!`. `flush` tells whether all went well.
impl Write for File {
    fn write(&mut self, text: &str) {
        let _ = self.put(text.bytes());
    }
}

impl Drop for File {
    fn drop(&mut self) {
        #[unsafe(ffi)]
        {
            free(self.line);

            if self.owned {
                fclose(self.file);
            }
        }
    }
}

// The bytes of a whole file.
pub fn read(path: &str) -> Result<Vec<u8>, Error> {
    File::open(path)?.rest()
}

// The text of a whole file, which has to be UTF-8.
pub fn text(path: &str) -> Result<Str, Error> {
    match Str::check(read(path)?) {
        Some(text) => Ok(text),
        None => Err(Error::INVALID),
    }
}

// Makes a file with these bytes, in place of one that was there.
pub fn write(path: &str, bytes: &[u8]) -> Result<(), Error> {
    let mut file = File::create(path)?;

    file.put(bytes)?;
    file.flush()
}

// Removes a file, or an empty folder.
pub fn remove(path: &str) -> Result<(), Error> {
    let path = ended(path)?;

    checked(#[unsafe(ffi)] gone(path.bytes() as *const u8))?;
    Ok(())
}

// Gives a file or a folder another name. A file with that name is replaced.
pub fn rename(from: &str, to: &str) -> Result<(), Error> {
    let from = ended(from)?;
    let to = ended(to)?;

    checked(#[unsafe(ffi)] moved(from.bytes() as *const u8, to.bytes() as *const u8))?;
    Ok(())
}

// Whether there is a file or a folder.
pub fn exists(path: &str) -> bool {
    match ended(path) {
        Ok(path) => #[unsafe(ffi)] access(path.bytes() as *const u8, 0) == 0,
        Err(_) => false,
    }
}

// Makes a folder.
pub fn folder(path: &str) -> Result<(), Error> {
    let path = ended(path)?;

    checked(#[unsafe(ffi)] mkdir(path.bytes() as *const u8, 0x1ff))?;
    Ok(())
}

// Where the name is in what `readdir` returns.
#[when(os == "linux" && (word == "64" || abi == "musl"))]
const NAME: usize = 19;

#[when(os == "linux" && !(word == "64" || abi == "musl"))]
const NAME: usize = 11;

#[when(apple)]
const NAME: usize = 21;

#[when(!(os == "linux" || apple))]
const NAME: usize = 24;

// The names of all that is in a folder, in the order of their bytes.
pub fn list(path: &str) -> Result<Vec<Str>, Error> {
    let path = ended(path)?;
    let dir = #[unsafe(ffi)] opendir(path.bytes() as *const u8);

    if dir as usize == 0 {
        return Err(Error::last());
    }

    let mut all = Vec::new();

    #[unsafe(mem, ffi)]
    {
        loop {
            let entry = readdir(dir);

            if entry as usize == 0 {
                break;
            }

            let name = copied(entry.at(NAME));

            if &*name != "." && &*name != ".." {
                all.push(name);
            }
        }

        closedir(dir);
    }

    all.sort_by(|a, b| **a < **b);
    Ok(all)
}
