// The network.

#![when(unix)]

use c::{again, checked};
use unix::time::Secs;

pub use addr::{each, lookup, text};

pub type Socket = i32;

// What a read or a write that took too long fails with: `EAGAIN`.
#[when(!(apple || os == "freebsd" || os == "netbsd" || os == "openbsd" || os == "dragonfly"))]
pub const LATE: i32 = 11;

#[when(apple || os == "freebsd" || os == "netbsd" || os == "openbsd" || os == "dragonfly")]
pub const LATE: i32 = 35;

// Where the two pointers of an `addrinfo` are: Linux has the address first, and the others the
// name.
#[repr(c)]
struct Info {
    flags: i32,
    family: i32,
    kind: i32,
    protocol: i32,
    size: u32,
    first: *const u8,
    second: *const u8,
    next: *const Info,
}

#[when((os == "linux" && abi != "android") || os == "emscripten" || os == "hurd"
    || os == "fuchsia")]
const ADDRESS_FIRST: bool = true;

#[when(!((os == "linux" && abi != "android") || os == "emscripten" || os == "hurd"
    || os == "fuchsia"))]
const ADDRESS_FIRST: bool = false;

extern "C" {
    fn getaddrinfo(
        host: *const u8,
        port: *const u8,
        want: *const Info,
        to: *mut *const Info,
    ) -> i32;
    fn freeaddrinfo(all: *const Info);
    fn getnameinfo(
        from: *const u8,
        size: u32,
        host: *mut u8,
        host_size: usize,
        port: *mut u8,
        port_size: usize,
        how: i32,
    ) -> i32;
    fn setsockopt(file: i32, level: i32, what: i32, to: *const u8, size: u32) -> i32;
    fn getsockname(file: i32, to: *mut u8, size: *mut u32) -> i32;
    fn getpeername(file: i32, to: *mut u8, size: *mut u32) -> i32;
    fn send(file: i32, from: *const u8, size: usize, how: i32) -> isize;
    fn recv(file: i32, to: *mut u8, size: usize, how: i32) -> isize;
    fn sendto(
        file: i32,
        from: *const u8,
        size: usize,
        how: i32,
        to: *const u8,
        to_size: u32,
    ) -> isize;
    fn recvfrom(
        file: i32,
        to: *mut u8,
        size: usize,
        how: i32,
        from: *mut u8,
        from_size: *mut u32,
    ) -> isize;
    fn fcntl(file: i32, what: i32, ...) -> i32;

    #[name("socket")]
    fn made(family: i32, kind: i32, protocol: i32) -> i32;

    #[name("connect")]
    fn connected(file: i32, to: *const u8, size: u32) -> i32;

    #[name("bind")]
    fn bound(file: i32, to: *const u8, size: u32) -> i32;

    #[name("listen")]
    fn listening(file: i32, waiting: i32) -> i32;

    #[name("shutdown")]
    fn ended_writing(file: i32, how: i32) -> i32;

    #[name("close")]
    fn closed(file: i32) -> i32;
}

// The kind of a connection and that of datagrams. MIPS and Solaris have them the other way round.
#[when(os == "solaris" || os == "linux" && (arch == "mips" || arch == "mipsel"
    || arch == "mips64" || arch == "mips64el"))]
const KINDS: (i32, i32) = (2, 1);

#[when(!(os == "solaris" || os == "linux" && (arch == "mips" || arch == "mipsel"
    || arch == "mips64" || arch == "mips64el")))]
const KINDS: (i32, i32) = (1, 2);

// The flag of `socket` that keeps it from programs that this one starts. 0 where `fcntl` does
// that afterwards.
#[when(os == "linux" && !(arch == "sparc" || arch == "sparcel" || arch == "sparc64")
    || os == "solaris")]
const OWN: i32 = 0x80000;

#[when(os == "linux" && (arch == "sparc" || arch == "sparcel" || arch == "sparc64"))]
const OWN: i32 = 0x400000;

#[when(os == "freebsd" || os == "netbsd" || os == "dragonfly")]
const OWN: i32 = 0x10000000;

#[when(os == "openbsd")]
const OWN: i32 = 0x8000;

#[when(!(os == "linux" || os == "solaris" || os == "freebsd" || os == "netbsd"
    || os == "dragonfly" || os == "openbsd"))]
const OWN: i32 = 0;

// The flag of `send` that makes a cut connection an error, and no signal. Apple has an option
// of the socket for this.
#[when(os == "linux")]
const QUIET: i32 = 0x4000;

#[when(os == "freebsd")]
const QUIET: i32 = 0x20000;

#[when(os == "netbsd" || os == "openbsd" || os == "dragonfly")]
const QUIET: i32 = 0x400;

#[when(os == "solaris")]
const QUIET: i32 = 0x200;

#[when(os == "haiku")]
const QUIET: i32 = 0x800;

#[when(os == "aix")]
const QUIET: i32 = 0x100;

#[when(!(os == "linux" || os == "freebsd" || os == "netbsd" || os == "openbsd"
    || os == "dragonfly" || os == "solaris" || os == "haiku" || os == "aix"))]
const QUIET: i32 = 0;

// `SOL_SOCKET`, `SO_REUSEADDR`, `SO_RCVTIMEO` and `SO_SNDTIMEO`. Linux has its own numbers,
// some processors others, and 64-bit times with addresses of 32 bits have newer ones.
#[when(os == "linux" && (arch == "mips" || arch == "mipsel" || arch == "mips64"
    || arch == "mips64el"))]
const OPTIONS: (i32, i32, i32, i32) = (0xffff, 4, 0x1006, 0x1005);

#[when(os == "linux" && (arch == "sparc" || arch == "sparcel" || arch == "sparc64"))]
const OPTIONS: (i32, i32, i32, i32) = (0xffff, 4, 0x2000, 0x4000);

#[when(os == "linux" && (arch == "powerpc" || arch == "powerpcle" || arch == "powerpc64"
    || arch == "powerpc64le") && !((abi == "musl" || abi == "muslsf") && word == "32"))]
const OPTIONS: (i32, i32, i32, i32) = (1, 2, 18, 19);

#[when((os == "linux" || os == "emscripten") && !(arch == "mips" || arch == "mipsel"
    || arch == "mips64" || arch == "mips64el" || arch == "sparc" || arch == "sparcel"
    || arch == "sparc64" || (arch == "powerpc" || arch == "powerpcle" || arch == "powerpc64"
    || arch == "powerpc64le") && !((abi == "musl" || abi == "muslsf") && word == "32")
    || (abi == "musl" || abi == "muslsf") && word == "32" || arch == "riscv32"
    || arch == "loongarch32"))]
const OPTIONS: (i32, i32, i32, i32) = (1, 2, 20, 21);

#[when(os == "linux" && ((abi == "musl" || abi == "muslsf") && word == "32"
    && !(arch == "mips" || arch == "mipsel") || arch == "riscv32" || arch == "loongarch32"))]
const OPTIONS: (i32, i32, i32, i32) = (1, 2, 66, 67);

#[when(os == "haiku")]
const OPTIONS: (i32, i32, i32, i32) = (-1, 0x40, 0x40000006, 0x40000003);

#[when(!(os == "linux" || os == "emscripten" || os == "haiku"))]
const OPTIONS: (i32, i32, i32, i32) = (0xffff, 4, 0x1006, 0x1005);

// The `suseconds_t` of a `timeval`.
#[when(apple || os == "netbsd")]
type Micros = i32;

#[when(abi == "gnux32" || os == "emscripten" || (abi == "musl" || abi == "muslsf")
    && word == "32")]
type Micros = i64;

#[when(!(apple || os == "netbsd" || abi == "gnux32" || os == "emscripten"
    || (abi == "musl" || abi == "muslsf") && word == "32"))]
type Micros = isize;

#[repr(c)]
struct Limit {
    secs: Secs,
    micros: Micros,
}

// Linux, Android and Haiku have 1 and 2 for `NI_NUMERICHOST` and `NI_NUMERICSERV`, as OpenBSD
// has, and the others 2 and 8.
#[when(os == "linux" && abi != "android" || os == "openbsd" || os == "emscripten"
    || os == "hurd" || os == "fuchsia")]
const NUMBERS: i32 = 3;

#[when(!(os == "linux" && abi != "android" || os == "openbsd" || os == "emscripten"
    || os == "hurd" || os == "fuchsia"))]
const NUMBERS: i32 = 10;

// Calls `f` with the family, the protocol and the bytes of each address of `name` and `port`,
// until it returns `true`. Either may be null. `serves` is for one to listen at.
#[unsafe(mem)]
pub fn resolve<F: fn(i32, i32, &[u8]) -> bool>(
    name: *const u8,
    port: *const u8,
    udp: bool,
    serves: bool,
    f: F,
) -> Result<(), Error> {
    let want = Info {
        flags: serves as i32,
        family: 0,
        kind: if udp { KINDS.1 } else { KINDS.0 },
        protocol: 0,
        size: 0,
        first: 0 as usize as *const u8,
        second: 0 as usize as *const u8,
        next: 0 as usize as *const Info,
    };
    let mut all = 0 as usize as *const Info;
    let mut f = f;

    #[unsafe(mem, ffi)]
    {
        if getaddrinfo(name, port, &want as *const Info, &mut all as *mut *const Info) != 0 {
            return Err(Error::MISSING);
        }

        let mut next = all;

        while next as usize != 0 {
            let x = &*next;
            let at = if ADDRESS_FIRST { x.first } else { x.second };

            if f(x.family, x.protocol, __slice(at, x.size as usize)) {
                break;
            }

            next = x.next;
        }

        freeaddrinfo(all);
    }

    Ok(())
}

pub fn socket(family: i32, udp: bool, protocol: i32) -> Result<Socket, Error> {
    let kind = if udp { KINDS.1 } else { KINDS.0 };
    let s = checked(#[unsafe(ffi)] made(family, kind | OWN, protocol))?;

    prepare(s);
    Ok(s)
}

// What the flags of `socket` cannot say on this system.
fn prepare(s: Socket) {
    // F_SETFD with FD_CLOEXEC.
    #[unsafe(ffi)]
    if OWN == 0 {
        fcntl(s, 2, 1i32);
    }

    quiet(s);
}

// `SO_NOSIGPIPE`.
#[when(apple)]
fn quiet(s: Socket) {
    let _ = option(s, OPTIONS.0, 0x1022, &1i32);
}

#[when(!apple)]
fn quiet(s: Socket) {}

fn option<T>(s: Socket, level: i32, what: i32, value: &T) -> Result<(), Error> {
    let at = value as *const T as *const u8;

    checked(#[unsafe(ffi)] setsockopt(s, level, what, at, __size::<T>() as u32))?;
    Ok(())
}

pub fn close(s: Socket) {
    #[unsafe(ffi)]
    closed(s);
}

pub fn connect(s: Socket, at: &[u8]) -> Result<(), Error> {
    checked(#[unsafe(ffi)] connected(s, at as *const u8, at.len() as u32))?;
    Ok(())
}

// Listens at `at`, also if a connection there has just ended.
pub fn serve(s: Socket, at: &[u8]) -> Result<(), Error> {
    option(s, OPTIONS.0, OPTIONS.1, &1i32)?;
    bind(s, at)?;
    checked(#[unsafe(ffi)] listening(s, 128))?;
    Ok(())
}

pub fn bind(s: Socket, at: &[u8]) -> Result<(), Error> {
    checked(#[unsafe(ffi)] bound(s, at as *const u8, at.len() as u32))?;
    Ok(())
}

#[when(os == "linux" || os == "freebsd" || os == "netbsd" || os == "openbsd"
    || os == "dragonfly")]
extern "C" {
    fn accept4(file: i32, from: *mut u8, size: *mut u32, how: i32) -> i32;
}

#[when(os == "linux" || os == "freebsd" || os == "netbsd" || os == "openbsd"
    || os == "dragonfly")]
pub fn accept(s: Socket) -> Result<Socket, Error> {
    let (none, size) = (0 as usize as *mut u8, 0 as usize as *mut u32);

    again(|| #[unsafe(ffi)] accept4(s, none, size, OWN))
}

#[when(!(os == "linux" || os == "freebsd" || os == "netbsd" || os == "openbsd"
    || os == "dragonfly" || os == "windows" || os == "wasi"))]
extern "C" {
    #[name("accept")]
    fn taken(file: i32, from: *mut u8, size: *mut u32) -> i32;
}

#[when(!(os == "linux" || os == "freebsd" || os == "netbsd" || os == "openbsd"
    || os == "dragonfly" || os == "windows" || os == "wasi"))]
pub fn accept(s: Socket) -> Result<Socket, Error> {
    let (none, size) = (0 as usize as *mut u8, 0 as usize as *mut u32);
    let new = again(|| #[unsafe(ffi)] taken(s, none, size))?;

    prepare(new);
    Ok(new)
}

// Sends to the other end, or to `to` if that is not empty, and returns how many bytes went.
pub fn give(s: Socket, from: &[u8], to: &[u8]) -> Result<usize, Error> {
    let (bytes, size) = (from as *const u8, from.len());

    let n = again(
        || #[unsafe(ffi)]
        if to.len() == 0 {
            send(s, bytes, size, QUIET)
        } else {
            sendto(s, bytes, size, QUIET, to as *const u8, to.len() as u32)
        },
    )?;

    Ok(n as usize)
}

// Waits for bytes, and returns how many came, and how long the address is that they came from, if
// `from` is not empty.
pub fn take(s: Socket, to: &mut [u8], from: &mut [u8]) -> Result<(usize, usize), Error> {
    let (bytes, room) = (to as *mut u8, to.len());
    let (at, most) = (from as *mut u8, from.len() as u32);
    let mut size = most;
    let got = &mut size as *mut u32;

    let n = again(
        || #[unsafe(ffi)]
        if most == 0 { recv(s, bytes, room, 0) } else { recvfrom(s, bytes, room, 0, at, got) },
    )?;

    Ok((n as usize, size as usize))
}

pub fn done_writing(s: Socket) -> Result<(), Error> {
    // SHUT_WR.
    checked(#[unsafe(ffi)] ended_writing(s, 1))?;
    Ok(())
}

// Writes the address of this end, or of the other one, to `to`, and returns how long it is.
pub fn name(s: Socket, other: bool, to: &mut [u8]) -> Result<usize, Error> {
    let at = to as *mut u8;
    let mut size = to.len() as u32;
    let got = &mut size as *mut u32;

    checked(#[unsafe(ffi)] if other { getpeername(s, at, got) } else { getsockname(s, at, got) })?;
    Ok(size as usize)
}

// Reads and writes give up after `nanos`, or never for 0.
pub fn limit(s: Socket, nanos: u64) -> Result<(), Error> {
    // A part of a microsecond counts as a whole one, since 0 is no limit.
    let micros = nanos.div_up(1000);
    let time = Limit {
        secs: (micros / 1000000).min(Secs::MAX as u64) as Secs,
        micros: (micros % 1000000) as Micros,
    };

    option(s, OPTIONS.0, OPTIONS.2, &time)?;
    option(s, OPTIONS.0, OPTIONS.3, &time)
}

// Writes the host and the port of an address as numbers, each with a zero behind it.
pub fn numbers(at: &[u8], host: &mut [u8], port: &mut [u8]) -> Result<(), Error> {
    let found = #[unsafe(ffi)]
    getnameinfo(
        at as *const u8,
        at.len() as u32,
        host as *mut u8,
        host.len(),
        port as *mut u8,
        port.len(),
        NUMBERS,
    );

    if found != 0 { Err(Error::INVALID) } else { Ok(()) }
}
