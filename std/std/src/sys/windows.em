// Windows, by its library for C, and by its own functions where that has none. Paths and other
// texts are UTF-16 there.

use alloc::{Str, Vec};
use core::{ptr, utf8};
use sys::{checked, ended, Error, How, Info, Kind};

// Errors.

extern "C" {
    #[name("_errno")]
    pub fn place() -> *const i32;

    fn strerror(code: i32) -> *const u8;
    fn GetLastError() -> u32;
    fn FormatMessageW(
        flags: u32,
        from: *const u8,
        code: u32,
        language: u32,
        to: *mut u16,
        room: u32,
        args: *const u8,
    ) -> u32;
}

pub const MISSING: i32 = 2;
pub const AGAIN: i32 = 4;
pub const DENIED: i32 = 13;
pub const EXISTS: i32 = 17;
pub const INVALID: i32 = 22;

// Why the last function of Win32 failed. The usual reasons have the number of C, and others the
// number of Windows below zero.
fn last() -> Error {
    let code = #[unsafe(ffi)]
    GetLastError();

    match code {
        2 | 3 | 267 => Error::MISSING,
        5 | 32 => Error::DENIED,
        80 | 183 => Error::EXISTS,
        87 | 123 => Error::INVALID,
        _ => Error::new(0 -% code as i32),
    }
}

// `ok` if a function of Win32 did not return 0.
fn done(result: i32) -> Result<(), Error> {
    if result == 0 { Err(last()) } else { Ok(()) }
}

pub fn message(code: i32) -> Str {
    if code >= 0 {
        return #[unsafe(mem, ffi)]
        sys::copied(strerror(code));
    }

    let mut to = [0u16; 512];
    let n = #[unsafe(ffi)]
    // `FORMAT_MESSAGE_FROM_SYSTEM` and `FORMAT_MESSAGE_IGNORE_INSERTS`.
    FormatMessageW(
        0x1200,
        ptr::null::<u8>(),
        0 -% code as u32,
        0,
        &mut to as *mut u16,
        512,
        ptr::null::<u8>(),
    );
    let text = from_wide(&to[..n as usize]);

    Str::from(text.trim_end())
}

// UTF-16.

// `text` as UTF-16 with a zero behind it. One inside would hide the rest from Windows.
fn wide(text: &str) -> Result<Vec<u16>, Error> {
    let mut all = Vec::with(text.len() + 1);

    for c in text.chars() {
        if c == 0 {
            return Err(Error::INVALID);
        }

        if c < 0x10000 {
            all.push(c as u16);
        } else {
            let x = c - 0x10000;

            all.push(0xd800 + (x >> 10) as u16);
            all.push(0xdc00 + (x & 0x3ff) as u16);
        }
    }

    all.push(0);
    Ok(all)
}

// The text of UTF-16, with a sign in place of each half of a pair that stands alone.
fn from_wide(all: &[u16]) -> Str {
    let mut text = Str::with(all.len());
    let mut i = 0usize;

    while i < all.len() {
        let mut c = all[i] as u32;

        i += 1;

        if c >= 0xd800 && c < 0xe000 {
            if c < 0xdc00 && i < all.len() && all[i] >= 0xdc00 && all[i] < 0xe000 {
                c = 0x10000 + ((c - 0xd800) << 10) + (all[i] as u32 - 0xdc00);
                i += 1;
            } else {
                c = 0xfffd;
            }
        }

        // Only halves of pairs have the numbers that are left out here.
        if c <= 0x10ffff && (c < 0xd800 || c >= 0xe000) {
            text.push(c);
        }
    }

    text
}

// The UTF-16 up to the first zero.
#[unsafe(mem)]
fn until_zero(at: *const u16) -> &[u16] {
    let mut n = 0usize;

    #[unsafe(mem)]
    {
        while *at.at(n) != 0 {
            n += 1;
        }

        __slice(at, n)
    }
}

// Output.

extern "C" {
    fn fwrite(from: *const u8, size: usize, n: usize, file: *mut u8) -> usize;
    fn __acrt_iob_func(file: u32) -> *mut u8;
}

// Sends what was printed. 1 is the output, and 2 is that for errors.
pub fn send(file: u32, text: &[u8]) {
    #[unsafe(ffi)]
    fwrite(text as *const u8, 1, text.len(), __acrt_iob_func(file));
}

// Files.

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

pub fn shut(file: i32) {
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
pub fn stat(path: &str, follow: bool) -> Result<Info, Error> {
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

pub fn temp_dir() -> Str {
    let mut to = [0u16; 512];
    let n = #[unsafe(ffi)]
    GetTempPathW(512, &mut to as *mut u16);

    from_wide(&to[..(n as usize).min(511)])
}

// Folders.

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

pub fn make(path: &str, private: bool) -> Result<(), Error> {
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

pub fn opened(path: &str) -> Result<Folder, Error> {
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

// Programs.

extern "C" {
    fn _open_osfhandle(handle: isize, flags: i32) -> i32;
    fn _get_osfhandle(file: i32) -> isize;

    fn CreatePipe(read: *mut isize, write: *mut isize, how: *const Security, size: u32) -> i32;
    fn SetHandleInformation(handle: isize, mask: u32, flags: u32) -> i32;
    fn CloseHandle(handle: isize) -> i32;
    fn GetStdHandle(which: u32) -> isize;
    fn CreateFileW(
        path: *const u16,
        access: u32,
        share: u32,
        how: *const Security,
        create: u32,
        flags: u32,
        template: isize,
    ) -> isize;
    fn CreateProcessW(
        name: *const u16,
        line: *mut u16,
        process: *const Security,
        thread: *const Security,
        inherit: i32,
        flags: u32,
        environment: *const u16,
        dir: *const u16,
        start: *const Start,
        made: *mut Made,
    ) -> i32;
    fn WaitForSingleObject(handle: isize, millis: u32) -> u32;
    fn GetExitCodeProcess(process: isize, code: *mut u32) -> i32;
    fn TerminateProcess(process: isize, code: u32) -> i32;
}

#[repr(c)]
struct Security {
    size: u32,
    descriptor: usize,
    inherit: i32,
}

#[repr(c)]
struct Start {
    size: u32,
    reserved: usize,
    desktop: usize,
    title: usize,
    place: [u32; 7],
    flags: u32,
    show: u16,
    reserved_size: u16,
    reserved_at: usize,
    input: isize,
    output: isize,
    errors: isize,
}

#[repr(c)]
struct Made {
    process: isize,
    thread: isize,
    id: u32,
    thread_id: u32,
}

// Handles that another program can get are only made while one holds this, so that no other one
// gets them by chance.
static SPAWNING: Atomic<u8> = Atomic::new(0);

struct Turn;

impl Turn {
    fn new() -> Self {
        while SPAWNING.cas(0, 1, SeqCst) != 0 {
            __pause();
        }

        Turn
    }
}

impl Drop for Turn {
    fn drop(&mut self) {
        SPAWNING.store(0, SeqCst);
    }
}

// A handle that is closed at its end.
struct Handle(isize);

impl Drop for Handle {
    fn drop(&mut self) {
        #[unsafe(ffi)]
        if self.0 != -1 {
            CloseHandle(self.0);
        }
    }
}

// Adds `word` as the start of programs of C reads it back: in quotes if it has spaces or quotes,
// with the backslashes before a quote doubled.
fn quote(line: &mut Str, word: &str) {
    if !word.empty() && !word.bytes().iter().any(|c| *c == ' ' || *c == '\t' || *c == '"') {
        *line += word;
        return;
    }

    let mut slashes = 0usize;

    line.push('"');

    for c in word.chars() {
        if c == '\\' {
            slashes += 1;
        } else {
            if c == '"' {
                for i in 0..slashes + 1 {
                    line.push('\\');
                }
            }

            slashes = 0;
        }

        line.push(c);
    }

    for i in 0..slashes {
        line.push('\\');
    }

    line.push('"');
}

// Batch files are run by a shell, which reads the arguments again.
fn batch(name: &str) -> bool {
    let mut n = name.len();

    while n > 0 && (name.bytes()[n - 1] == '.' || name.bytes()[n - 1] == ' ') {
        n -= 1;
    }

    if n < 4 || name.bytes()[n - 4] != '.' {
        return false;
    }

    let [a, b, c] = [
        name.bytes()[n - 3].lc(),
        name.bytes()[n - 2].lc(),
        name.bytes()[n - 1].lc(),
    ];

    a == 'b' && b == 'a' && c == 't' || a == 'c' && b == 'm' && c == 'd'
}

// An environment of another program: texts `name=value` with a zero behind each, and one more.
pub struct Block {
    all: Vec<u16>,
}

// The environment of this program with `vars` in it.
pub fn joined(vars: &[(Str, Str)]) -> Result<Block, Error> {
    let mut all = Vec::new();

    for (name, value) in &vars_all() {
        if !vars.iter().any(|x| same(&x.0, name)) {
            all.extend(&entry(name, value)?);
        }
    }

    for i in 0..vars.len() {
        let name: &str = &vars[i].0;

        if name.empty() || name.bytes().has(&'=') {
            return Err(Error::INVALID);
        }

        // The last value of a name counts.
        if !vars[i + 1..].iter().any(|x| same(&x.0, name)) {
            all.extend(&entry(name, &vars[i].1)?);
        }
    }

    all.push(0);
    Ok(Block { all })
}

fn entry(name: &str, value: &str) -> Result<Vec<u16>, Error> {
    let mut all = Str::from(name);

    all += "=";
    all += value;
    wide(&all)
}

// Names of the environment do not tell lower from upper case.
fn same(a: &str, b: &str) -> bool {
    if a.len() != b.len() {
        return false;
    }

    for i in 0..a.len() {
        if a.bytes()[i].lc() != b.bytes()[i].lc() {
            return false;
        }
    }

    true
}

// A program that runs.
pub struct Process {
    handle: Handle,
    id: u32,
}

impl Process {
    pub fn id(&self) -> u32 {
        self.id
    }

    pub fn wait(&mut self) -> Result<i32, Error> {
        let mut code = 0u32;

        #[unsafe(ffi)]
        {
            if WaitForSingleObject(self.handle.0, NONE) == NONE {
                return Err(last());
            }

            done(GetExitCodeProcess(self.handle.0, &mut code as *mut u32))?;
        }

        Ok(code as i32)
    }

    // One that has ended by itself cannot be ended again, which is no error.
    pub fn kill(&mut self) -> Result<(), Error> {
        #[unsafe(ffi)]
        if TerminateProcess(self.handle.0, 1) == 0 && WaitForSingleObject(self.handle.0, 0) != 0 {
            return Err(last());
        }

        Ok(())
    }
}

// The handle that the other program gets for `which` of this one.
fn standard(which: u32) -> isize {
    #[unsafe(ffi)]
    let handle = GetStdHandle(which);

    // `HANDLE_FLAG_INHERIT`.
    #[unsafe(ffi)]
    SetHandleInformation(handle, 1, 1);
    handle
}

// What another program reads in place of the input of this one.
pub struct Feed {
    handle: Handle,
}

// A file with `bytes` that only the handle knows, so that writing to the program never waits.
pub fn fed(bytes: &[u8]) -> Result<Feed, Error> {
    let temp = file::temp()?;

    file::write(&temp, bytes)?;

    let path = wide(&temp)?;
    let inherit = Security { size: __size::<Security>() as u32, descriptor: 0, inherit: 1 };

    // To read, shared with all, and `OPEN_EXISTING`.
    let handle = #[unsafe(ffi)]
    CreateFileW(
        &path[0] as *const u16,
        0x80000000,
        7,
        &inherit as *const Security,
        3,
        0x80,
        0,
    );

    if handle == -1 {
        return Err(last());
    }

    Ok(Feed { handle: Handle(handle) })
}

// Starts a program. `words` are its name and its arguments, `dir` is the folder to run it in, or
// empty. With `capture`, what it writes comes from the file that is returned.
pub fn spawn(
    words: &[Str],
    dir: &str,
    block: Option<Block>,
    feed: Option<Feed>,
    capture: bool,
) -> Result<(Process, Option<i32>), Error> {
    if batch(&words[0]) {
        return Err(Error::INVALID);
    }

    let mut line = Str::new();

    for i in 0..words.len() {
        if i > 0 {
            line.push(' ');
        }

        quote(&mut line, &words[i]);
    }

    let mut line = wide(&line)?;
    let dir_wide = wide(dir)?;
    let inherit = Security { size: __size::<Security>() as u32, descriptor: 0, inherit: 1 };
    let turn = Turn::new();
    let (mut from, mut to) = (Handle(-1), Handle(-1));

    if capture {
        #[unsafe(ffi)]
        {
            done(CreatePipe(
                &mut from.0 as *mut isize,
                &mut to.0 as *mut isize,
                &inherit as *const Security,
                0,
            ))?;
            SetHandleInformation(from.0, 1, 0);
        }
    }

    let start = Start {
        size: __size::<Start>() as u32,
        reserved: 0,
        desktop: 0,
        title: 0,
        place: [0; 7],
        // `STARTF_USESTDHANDLES`.
        flags: 0x100,
        show: 0,
        reserved_size: 0,
        reserved_at: 0,
        input: match &feed {
            Some(x) => x.handle.0,
            None => standard(0xfffffff6),
        },
        output: if capture { to.0 } else { standard(0xfffffff5) },
        errors: standard(0xfffffff4),
    };
    let mut made = Made { process: 0, thread: 0, id: 0, thread_id: 0 };

    std::flush();

    let env = match &block {
        Some(block) => &block.all[0] as *const u16,
        None => ptr::null::<u16>(),
    };
    let at = if dir.empty() { ptr::null::<u16>() } else { &dir_wide[0] as *const u16 };

    // `CREATE_UNICODE_ENVIRONMENT`.
    done(
        #[unsafe(ffi)]
        CreateProcessW(
            ptr::null::<u16>(),
            &mut line[0] as *mut u16,
            ptr::null::<Security>(),
            ptr::null::<Security>(),
            1,
            0x400,
            env,
            at,
            &start as *const Start,
            &mut made as *mut Made,
        ),
    )?;

    #[unsafe(ffi)]
    CloseHandle(made.thread);

    let from = if capture {
        let handle = replace(&mut from.0, -1);

        #[unsafe(ffi)]
        let file = _open_osfhandle(handle, 0x8000);

        Some(checked(file)?)
    } else {
        None
    };

    Ok((Process { handle: Handle(made.process), id: made.id }, from))
}

// The environment.

extern "C" {
    fn GetCommandLineW() -> *const u16;
    fn CommandLineToArgvW(line: *const u16, count: *mut i32) -> *const *const u16;
    fn LocalFree(at: *const u8) -> usize;
    fn GetEnvironmentVariableW(name: *const u16, to: *mut u16, room: u32) -> u32;
    fn SetEnvironmentVariableW(name: *const u16, value: *const u16) -> i32;
    fn GetEnvironmentStringsW() -> *const u16;
    fn FreeEnvironmentStringsW(at: *const u16) -> i32;
    fn SetLastError(code: u32);
}

// The words of the command line, which the start of a program of C only has in one code page.
pub fn args(at: usize) -> Vec<Str> {
    let mut all = Vec::new();
    let mut count = 0i32;

    #[unsafe(mem, ffi)]
    {
        let words = CommandLineToArgvW(GetCommandLineW(), &mut count as *mut i32);

        if words as usize == 0 {
            return all;
        }

        for i in 0..count as usize {
            all.push(from_wide(until_zero(*words.at(i))));
        }

        LocalFree(words as *const u8);
    }

    all
}

pub fn var(name: &str) -> Option<Str> {
    let name = wide(name).value()?;
    let mut to = Vec::repeat(0u16, 256);

    loop {
        #[unsafe(ffi)]
        SetLastError(0);

        let n = #[unsafe(ffi)]
        GetEnvironmentVariableW(&name[0] as *const u16, &mut to[0] as *mut u16, to.len() as u32)
            as usize;

        // `ERROR_ENVVAR_NOT_FOUND`: a variable can also be empty.
        if n == 0 && #[unsafe(ffi)] GetLastError() == 203 {
            return None;
        }

        if n < to.len() {
            return Some(from_wide(&to[..n]));
        }

        to = Vec::repeat(0u16, n + 1);
    }
}

#[unsafe(mem)]
pub fn set(name: &str, value: &str) -> Result<(), Error> {
    if name.empty() || name.bytes().has(&'=') {
        return Err(Error::INVALID);
    }

    let name = wide(name)?;
    let value = wide(value)?;

    done(
        #[unsafe(ffi)]
        SetEnvironmentVariableW(&name[0] as *const u16, &value[0] as *const u16),
    )
}

pub fn vars() -> Vec<(Str, Str)> {
    let mut all = vars_all();

    all.keep(|x| !x.0.empty());
    all
}

// All variables, also the hidden ones with an empty name that hold the folder of each drive.
fn vars_all() -> Vec<(Str, Str)> {
    let mut all = Vec::new();

    #[unsafe(mem, ffi)]
    {
        let block = GetEnvironmentStringsW();

        if block as usize == 0 {
            return all;
        }

        let mut at = block;

        while *at != 0 {
            let part = until_zero(at);
            let both = from_wide(part);

            if let Some(i) = both.bytes().find(&'=') {
                all.push((Str::from(both.sub(0, i)), Str::from(both.sub(i + 1, both.len()))));
            }

            at = at.at(part.len() + 1);
        }

        FreeEnvironmentStringsW(block);
    }

    all
}

pub fn home() -> Option<Str> {
    if let Some(home) = var("USERPROFILE") {
        return Some(home);
    }

    let mut home = var("HOMEDRIVE")?;

    home += &var("HOMEPATH")?;
    Some(home)
}

// Time.

extern "C" {
    fn QueryPerformanceCounter(to: *mut i64) -> i32;
    fn QueryPerformanceFrequency(to: *mut i64) -> i32;
    fn GetSystemTimePreciseAsFileTime(to: *mut u64);
    fn Sleep(millis: u32);
}

pub fn now() -> u64 {
    let (mut ticks, mut each) = (0i64, 1i64);

    #[unsafe(ffi)]
    {
        QueryPerformanceCounter(&mut ticks as *mut i64);
        QueryPerformanceFrequency(&mut each as *mut i64);
    }

    (ticks as u128 * 1000000000 / each.max(1) as u128) as u64
}

pub fn unix() -> u64 {
    let mut t = 0u64;

    #[unsafe(ffi)]
    GetSystemTimePreciseAsFileTime(&mut t as *mut u64);

    // It counts parts of 100 nanoseconds since the year 1601.
    (t -% 116444736000000000) *% 100
}

pub fn sleep(nanos: u64) {
    let mut left = nanos.div_up(1000000);

    while left > 0 {
        let part = left.min(1000000000);

        #[unsafe(ffi)]
        Sleep(part as u32);
        left -= part;
    }
}
