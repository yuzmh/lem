// Reading and writing in large parts, for files, sockets and the input: whatever is a `Stream`.

use alloc::{Str, Vec};
use core::{fmt::Write, utf8};
use os::Error;

// What gives bytes, takes them, or both.
pub trait Stream {
    // Waits for bytes, and returns how many are in `to`. 0 means the end.
    fn read(&mut self, to: &mut [u8]) -> Result<usize, Error>;

    // Writes some of `from`, and returns how many bytes.
    fn write_some(&mut self, from: &[u8]) -> Result<usize, Error>;

    // Goes back over `n` bytes that were read, where the stream can.
    fn back(&mut self, n: usize) -> bool {
        false
    }

    // Writes all of `bytes`.
    fn put(&mut self, bytes: &[u8]) -> Result<(), Error> {
        let mut n = 0usize;

        while n < bytes.len() {
            n += self.write_some(&bytes[n..])?;
        }

        Ok(())
    }

    // Reads until `to` is full or the end comes, and returns how many bytes there are.
    fn fill(&mut self, to: &mut [u8]) -> Result<usize, Error> {
        let mut n = 0usize;

        while n < to.len() {
            let k = self.read(&mut to[n..])?;

            if k == 0 {
                break;
            }

            n += k;
        }

        Ok(n)
    }

    // All that is left.
    fn rest(&mut self) -> Result<Vec<u8>, Error> {
        let mut all = Vec::new();

        gather(self, &mut all)?;
        Ok(all)
    }

    // Sends what is still kept, if the stream keeps any.
    fn flush(&mut self) -> Result<(), Error> {
        Ok(())
    }
}

// Adds all that is left in `from` to `to`.
fn gather<S: Stream>(from: &mut S, to: &mut Vec<u8>) -> Result<(), Error> {
    let mut part = [0u8; 65536];

    loop {
        let n = from.read(&mut part)?;

        if n == 0 {
            return Ok(());
        }

        to.extend(&part[..n]);
    }
}

// Copies all that is left in `from` to `to`, and returns how many bytes.
pub fn copy<A: Stream, B: Stream>(from: &mut A, to: &mut B) -> Result<u64, Error> {
    let mut part = [0u8; 65536];
    let mut all = 0u64;

    loop {
        let n = from.read(&mut part)?;

        if n == 0 {
            to.flush()?;
            return Ok(all);
        }

        to.put(&part[..n])?;
        all += n as u64;
    }
}

// The bytes that are kept to read ahead, or before they are written.
const PART: usize = 16384;

// A stream with room to read ahead and to write late, so that small parts cost little. What is
// kept to be written is sent by `flush`, before the next read, and at the end. Both ways have
// their own room, so a socket can read and write in turn.
pub struct Buffered<S> {
    stream: S,
    // Those from `at` to `end` have been read and not taken yet.
    from: Vec<u8>,
    at: usize,
    end: usize,
    // Still to write: the first `n` bytes of `to`.
    to: Vec<u8>,
    n: usize,
    // The first byte that could not be written is told by `flush` too.
    wrong: Option<Error>,
    // `send`, once something was kept, so that a program that only reads does not carry it.
    sends: Option<fn(&mut Buffered<S>) -> Result<(), Error>>,
}

impl Buffered<S> {
    pub fn new(stream: S) -> Self {
        Self { stream, from: Vec::new(), at: 0, end: 0, to: Vec::new(), n: 0, wrong: None, sends: None }
    }

    // The stream itself. What was read ahead is not in it any more.
    pub fn stream(&mut self) -> &mut S {
        &mut self.stream
    }

    // Sends what is kept, and forgets what was read ahead, so that the stream can jump.
    pub fn reset(&mut self) -> Result<(), Error> {
        self.flush()?;
        self.at = 0;
        self.end = 0;
        Ok(())
    }

    // Sends what is kept to be written, before something is read.
    fn send(&mut self) -> Result<(), Error> {
        if self.n == 0 {
            return Ok(());
        }

        let result = self.stream.put(&self.to[..self.n]);

        self.n = 0;

        if let Err(why) = result {
            self.wrong = Some(why);
        }

        result
    }

    // Keeps `bytes` behind those that are kept.
    #[inline]
    // There has to be room for them.
    fn keep(&mut self, bytes: &[u8]) {
        let all = &mut self.to[..] as *mut u8;

        #[unsafe(mem)]
        __copy(bytes as *const u8, all.at(self.n), bytes.len());
        self.n += bytes.len();
    }

    // What `put` does when the bytes cannot just be kept.
    fn put_slow(&mut self, bytes: &[u8]) -> Result<(), Error> {
        // Where the stream can go back, it does so over what was not taken.
        if self.at < self.end && self.stream.back(self.end - self.at) {
            self.at = 0;
            self.end = 0;
        }

        if self.to.empty() {
            self.to = Vec::repeat(0u8, PART);
            self.sends = Some(Self::send);
        }

        if bytes.len() > self.to.len() - self.n {
            self.send()?;
        }

        if bytes.len() < self.to.len() {
            self.keep(bytes);
            return Ok(());
        }

        let result = self.stream.put(bytes);

        if let Err(why) = result {
            self.wrong = Some(why);
        }

        result
    }

    // Sends what is kept, if something is.
    #[inline]
    fn sent(&mut self) -> Result<(), Error> {
        match self.sends {
            Some(send) => send(self),
            None => Ok(()),
        }
    }

    // Reads more behind what is kept, and returns how many bytes. 0 means the end.
    fn more(&mut self) -> Result<usize, Error> {
        if self.at > 0 {
            let n = self.end - self.at;
            let all = &mut self.from[..] as *mut u8;

            #[unsafe(mem)]
            __copy(all.at(self.at), all, n);
            self.at = 0;
            self.end = n;
        }

        if self.from.empty() {
            self.from = Vec::repeat(0u8, PART);
        }

        let n = self.stream.read(&mut self.from[self.end..])?;

        self.end += n;
        Ok(n)
    }

    // The next line without its end, or `None` behind the last one.
    pub fn line(&mut self) -> Result<Option<&str>, Error> {
        self.sent()?;

        // Where the search for the end of the line goes on.
        let mut seen = self.at;
        let (from, mut to, next) = loop {
            if let Some(i) = utf8::byte(&self.from[..self.end], 10, seen) {
                break (self.at, i, i + 1);
            }

            // What is kept moves to the front, and a line that fills all of it gets more room.
            seen = self.end - self.at;

            if seen == self.from.len() && seen > 0 {
                self.from.resize(2 * seen, 0);
            }

            if self.more()? == 0 {
                if self.at == self.end {
                    return Ok(None);
                }

                break (self.at, self.end, self.end);
            }
        };

        self.at = next;

        if to > from && self.from[to - 1] == '\r' {
            to -= 1;
        }

        match utf8::check(&self.from[from..to]) {
            Some(text) => Ok(Some(text)),
            None => Err(Error::INVALID),
        }
    }

    // Takes what is kept from the front, and returns how many bytes fit in `to`.
    fn taken(&mut self, to: &mut [u8]) -> usize {
        let n = (self.end - self.at).min(to.len());

        to[..n].set(&self.from[self.at..self.at + n]);
        self.at += n;
        n
    }
}

impl Stream for Buffered<S> {
    #[inline]
    fn read(&mut self, to: &mut [u8]) -> Result<usize, Error> {
        self.sent()?;

        if self.at == self.end {
            // Large parts go there at once.
            if to.len() >= PART {
                return self.stream.read(to);
            }

            self.at = 0;
            self.end = 0;
            self.more()?;
        }

        Ok(self.taken(to))
    }

    fn write_some(&mut self, from: &[u8]) -> Result<usize, Error> {
        self.put(from)?;
        Ok(from.len())
    }

    // Keeps `bytes`, or writes them if they do not fit.
    #[inline]
    fn put(&mut self, bytes: &[u8]) -> Result<(), Error> {
        if self.at == self.end && bytes.len() <= self.to.len() - self.n {
            self.keep(bytes);
            return Ok(());
        }

        self.put_slow(bytes)
    }

    fn rest(&mut self) -> Result<Vec<u8>, Error> {
        self.sent()?;

        let mut all = Vec::new();

        all.extend(&self.from[self.at..self.end]);
        self.at = 0;
        self.end = 0;
        gather(&mut self.stream, &mut all)?;
        Ok(all)
    }

    // Sends what is still kept, and tells whether all until now was written.
    fn flush(&mut self) -> Result<(), Error> {
        self.sent()?;

        match self.wrong {
            Some(why) => Err(why),
            None => Ok(()),
        }
    }
}

// For `write!`. `flush` tells whether all went well.
impl Write for Buffered<S> {
    #[inline]
    fn write(&mut self, text: &str) {
        let _ = self.put(text.bytes());
    }
}

impl Drop for Buffered<S> {
    fn drop(&mut self) {
        let _ = self.sent();

        // Another one gets what was not taken, if the stream can give it back.
        if self.at < self.end {
            self.stream.back(self.end - self.at);
        }
    }
}
