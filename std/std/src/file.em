// Files, which are read and written in large parts, and what is known of them.

use alloc::{fmt, Str, Vec};
use core::{fmt::Write, ptr, utf8};
use sys::{host, Error, How};

pub use sys::{Info, Kind};

extern "C" {
    fn malloc(size: usize) -> *mut u8;
    fn realloc(at: *mut u8, size: usize) -> *mut u8;
    fn free(at: *mut u8);
    fn memchr(at: *const u8, byte: i32, size: usize) -> *const u8;
}

// The bytes that a file keeps to read ahead, or before it writes them.
const PART: usize = 16384;

pub struct File {
    // The number of the system.
    file: i32,
    // The input of the program stays open.
    owned: bool,
    // Room for `cap` bytes, which C gives: `PART`, or more for a long line. Those from `at` to
    // `end` have been read and not taken yet, or are still to be written. It is taken when it is
    // first needed.
    buf: *mut u8,
    cap: usize,
    at: usize,
    end: usize,
    writes: bool,
    // The first byte that could not be written is told by `flush` too.
    wrong: Option<Error>,
}

impl File {
    fn new(file: i32, owned: bool) -> Self {
        let buf = ptr::null_mut::<u8>();

        Self { file, owned, buf, cap: 0, at: 0, end: 0, writes: false, wrong: None }
    }

    fn with(path: &str, how: How) -> Result<Self, Error> {
        Ok(Self::new(host::open(path, how)?, true))
    }

    // Opens a file to read it.
    pub fn open(path: &str) -> Result<Self, Error> {
        Self::with(path, How::Read)
    }

    // Opens an empty file to write it. What it had is gone.
    pub fn create(path: &str) -> Result<Self, Error> {
        Self::with(path, How::Create)
    }

    // Opens a file to write behind what it has.
    pub fn append(path: &str) -> Result<Self, Error> {
        Self::with(path, How::Append)
    }

    // What is typed, or what another program sends. It is read ahead, so keep one for as long as
    // the program reads it.
    pub fn input() -> Self {
        Self::new(host::input(), false)
    }

    fn room(&mut self) {
        if self.cap == 0 {
            self.grow(PART);
        }
    }

    fn grow(&mut self, cap: usize) {
        #[unsafe(ffi)]
        let buf = realloc(self.buf, cap);

        // Without memory the program ends, as with `alloc`.
        assert!(buf as usize != 0);
        self.buf = buf;
        self.cap = cap;
    }

    // The bytes from `from` to before `to`.
    #[pre(from <= to && to <= self.cap)]
    fn kept(&self, from: usize, to: usize) -> &[u8] {
        #[unsafe(mem)]
        __slice(self.buf.at(from), to - from)
    }

    // Keeps `bytes` behind those that are kept.
    #[inline]
    #[pre(bytes.len() <= self.cap - self.end)]
    fn keep(&mut self, bytes: &[u8]) {
        #[unsafe(mem)]
        __copy(bytes as *const u8, self.buf.at(self.end), bytes.len());
        self.end += bytes.len();
    }

    // Gets ready to read: what was written is sent first.
    fn reading(&mut self) -> Result<(), Error> {
        if self.writes {
            self.send()?;
            self.writes = false;
        }

        self.room();
        Ok(())
    }

    // Gets ready to write: the system goes back to what was not taken.
    fn writing(&mut self) -> Result<(), Error> {
        if !self.writes {
            self.back()?;
            self.writes = true;
        }

        self.room();
        Ok(())
    }

    fn back(&mut self) -> Result<(), Error> {
        if self.at < self.end {
            host::seek(self.file, 0 - (self.end - self.at) as i64, 1)?;
        }

        self.at = 0;
        self.end = 0;
        Ok(())
    }

    // Reads more behind what is kept, and returns how many bytes. 0 means the end.
    fn more(&mut self) -> Result<usize, Error> {
        if self.at > 0 {
            let left = self.end - self.at;

            #[unsafe(mem)]
            __copy(self.buf.at(self.at), self.buf, left);
            self.at = 0;
            self.end = left;
        }

        if self.end == self.cap {
            self.grow(self.cap * 2);
        }

        #[unsafe(mem)]
        let free = __slice_mut(self.buf.at(self.end), self.cap - self.end);
        let n = host::read(self.file, free)?;

        self.end += n;
        Ok(n)
    }

    // Reads up to `to.len()` bytes, and returns how many there were. Fewer are the last ones.
    #[inline]
    pub fn read(&mut self, to: &mut [u8]) -> Result<usize, Error> {
        let n = to.len();

        if !self.writes && n <= self.end - self.at {
            to.set(self.kept(self.at, self.at + n));
            self.at += n;
            return Ok(n);
        }

        self.read_slow(to)
    }

    fn read_slow(&mut self, to: &mut [u8]) -> Result<usize, Error> {
        self.reading()?;

        let mut n = 0usize;

        while n < to.len() {
            if self.at < self.end {
                let k = (self.end - self.at).min(to.len() - n);

                to[n..n + k].set(self.kept(self.at, self.at + k));
                self.at += k;
                n += k;
            } else if to.len() - n >= PART {
                // Large parts go there at once.
                let k = host::read(self.file, &mut to[n..])?;

                if k == 0 {
                    break;
                }

                n += k;
            } else {
                self.at = 0;
                self.end = 0;

                if self.more()? == 0 {
                    break;
                }
            }
        }

        Ok(n)
    }

    // All that is left.
    pub fn rest(&mut self) -> Result<Vec<u8>, Error> {
        self.reading()?;

        let mut all = Vec::new();

        all.extend(self.kept(self.at, self.end));
        self.at = 0;
        self.end = 0;

        let mut part = [0u8; 65536];

        loop {
            let n = host::read(self.file, &mut part)?;

            if n == 0 {
                return Ok(all);
            }

            all.extend(&part[..n]);
        }
    }

    // The next line without its end, or `None` behind the last one.
    pub fn line(&mut self) -> Result<Option<&str>, Error> {
        self.reading()?;

        // Where the search for the end of the line goes on.
        let mut seen = self.at;
        let (from, mut to, next) = loop {
            #[unsafe(ffi)]
            let found = memchr(self.buf.at(seen), 10, self.end - seen);

            if found as usize != 0 {
                let to = found as usize - self.buf as usize;

                break (self.at, to, to + 1);
            }

            // What is kept moves to the front.
            seen = self.end - self.at;

            if self.more()? == 0 {
                if self.at == self.end {
                    return Ok(None);
                }

                break (self.at, self.end, self.end);
            }
        };

        self.at = next;

        let line = self.kept(from, to);

        if to > from && line[to - from - 1] == '\r' {
            to -= 1;
        }

        match utf8::check(&line[..to - from]) {
            Some(text) => Ok(Some(text)),
            None => Err(Error::INVALID),
        }
    }

    // Writes all of `bytes`.
    #[inline]
    pub fn put(&mut self, bytes: &[u8]) -> Result<(), Error> {
        if self.writes && bytes.len() < self.cap - self.end {
            self.keep(bytes);
            return Ok(());
        }

        self.put_slow(bytes)
    }

    fn put_slow(&mut self, bytes: &[u8]) -> Result<(), Error> {
        self.writing()?;

        if bytes.len() >= self.cap - self.end {
            self.send()?;
        }

        if bytes.len() < self.cap {
            self.keep(bytes);
            return Ok(());
        }

        self.all(bytes)
    }

    // Gives `bytes` to the system, and remembers if it fails.
    fn all(&mut self, bytes: &[u8]) -> Result<(), Error> {
        let mut at = 0usize;

        while at < bytes.len() {
            match host::write(self.file, &bytes[at..]) {
                Ok(n) => at += n,
                Err(why) => {
                    self.wrong = Some(why);
                    return Err(why);
                }
            }
        }

        Ok(())
    }

    // Sends what is kept to be written.
    fn send(&mut self) -> Result<(), Error> {
        let n = self.end;

        self.end = 0;

        // Nothing changes these bytes while they are written.
        #[unsafe(mem)]
        let bytes = __slice(self.buf as *const u8, n);

        self.all(bytes)
    }

    // Sends what is still kept, and tells whether all until now was written.
    pub fn flush(&mut self) -> Result<(), Error> {
        if self.writes {
            self.send()?;
        }

        match self.wrong {
            Some(why) => Err(why),
            None => Ok(()),
        }
    }

    // Goes to the byte `at`.
    pub fn seek(&mut self, at: usize) -> Result<(), Error> {
        self.flush()?;
        self.at = 0;
        self.end = 0;
        self.writes = false;
        host::seek(self.file, at as i64, 0)?;
        Ok(())
    }

    // The bytes of the file.
    pub fn size(&mut self) -> Result<usize, Error> {
        if self.writes {
            self.flush()?;
        }

        let at = host::seek(self.file, 0, 1)?;
        let size = host::seek(self.file, 0, 2)?;

        host::seek(self.file, at as i64, 0)?;
        Ok(size as usize)
    }
}

// For `write!`. `flush` tells whether all went well.
impl Write for File {
    #[inline]
    fn write(&mut self, text: &str) {
        let _ = self.put(text.bytes());
    }
}

impl Drop for File {
    fn drop(&mut self) {
        if self.owned {
            let _ = self.flush();

            host::shut(self.file);
        } else {
            // Another one gets what was not taken, if the input is a file.
            let _ = self.back();
        }

        #[unsafe(ffi)]
        free(self.buf);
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

// Removes a file, a link or an empty folder.
pub fn remove(path: &str) -> Result<(), Error> {
    host::remove(path)
}

// Gives a file or a folder another name. A file with that name is replaced.
pub fn rename(from: &str, to: &str) -> Result<(), Error> {
    host::rename(from, to)
}

// Whether there is a file or a folder.
pub fn exists(path: &str) -> bool {
    host::exists(path)
}

// Gives a file a second time with the name `to`, with the same permissions.
pub fn copy(from: &str, to: &str) -> Result<(), Error> {
    host::copy(from, to)
}

// What is known of a file or a folder. A link is told of itself, not of what it leads to.
pub fn info(path: &str) -> Result<Info, Error> {
    host::stat(path, false)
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
        let _ = host::remove(&self.path);
    }
}

pub fn temp() -> Result<Temp, Error> {
    let path = unused(|path| {
        host::shut(host::open(path, How::New)?);
        Ok(())
    })?;

    Ok(Temp { path })
}

// A path in the folder for files that do not stay, where `make` has made something that was not
// there.
pub fn unused<F: fn(&str) -> Result<(), Error>>(make: F) -> Result<Str, Error> {
    let mut n = time::now();

    for i in 0..100 {
        let dir = host::temp_dir();
        let sep = if dir.ends(host::SEP) || dir.ends("/") { "" } else { host::SEP };
        let path = fmt!(&*dir, sep, "lem-", n);

        match make(&path) {
            Ok(_) => return Ok(path),
            Err(why) if why == Error::EXISTS => n = n *% 6364136223846793005 +% 1,
            Err(why) => return Err(why),
        }
    }

    Err(Error::EXISTS)
}
