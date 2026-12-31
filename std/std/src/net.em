// Connections in the network, on Linux.

use core::ptr;
use sys::{again, checked, ended, Error};

// One of the addresses that `getaddrinfo` finds.
#[repr(c)]
struct Info {
    flags: i32,
    family: i32,
    kind: i32,
    protocol: i32,
    size: u32,
    at: *const u8,
    name: *const u8,
    next: *const Info,
}

extern "C" {
    fn getaddrinfo(
        host: *const u8,
        port: *const u8,
        want: *const Info,
        to: *mut *const Info,
    ) -> i32;
    fn freeaddrinfo(all: *const Info);
    fn socket(family: i32, kind: i32, protocol: i32) -> i32;
    fn listen(file: i32, waiting: i32) -> i32;
    fn accept4(file: i32, from: *mut u8, size: *mut u32, how: i32) -> i32;
    fn setsockopt(file: i32, level: i32, what: i32, to: *const i32, size: u32) -> i32;
    fn getsockname(file: i32, to: *mut u8, size: *mut u32) -> i32;
    fn send(file: i32, from: *const u8, size: usize, how: i32) -> isize;
    fn recv(file: i32, to: *mut u8, size: usize, how: i32) -> isize;

    #[name("shutdown")]
    fn end(file: i32, how: i32) -> i32;

    #[name("connect")]
    fn connected(file: i32, to: *const u8, size: u32) -> i32;

    #[name("bind")]
    fn bound(file: i32, to: *const u8, size: u32) -> i32;

    #[name("close")]
    fn shut(file: i32) -> i32;
}

// The kind of a connection, and how to take a port that was just in use. MIPS has numbers of its
// own.
#[when(!(arch == "mips" || arch == "mipsel" || arch == "mips64" || arch == "mips64el"))]
const HOW: (i32, i32, i32) = (1, 1, 2);

#[when(arch == "mips" || arch == "mipsel" || arch == "mips64" || arch == "mips64el")]
const HOW: (i32, i32, i32) = (2, 0xffff, 4);

// Programs that this one starts do not get its sockets.
const OWN: i32 = 0x80000;
// A connection that was cut is an error, and no signal.
const QUIET: i32 = 0x4000;

// A connection that loses nothing and keeps the order.
pub struct Tcp(i32);

impl Tcp {
    // Connects to a server, such as `example.org:80` or `[::1]:80`.
    pub fn new(place: &str) -> Result<Self, Error> {
        opened(place, false)
    }

    // Waits for bytes, and returns how many came. 0 means that the other end is done.
    pub fn read(&mut self, to: &mut [u8]) -> Result<usize, Error> {
        Ok(again(|| #[unsafe(ffi)] recv(self.0, to as *mut u8, to.len(), 0))? as usize)
    }

    // Sends all of `bytes`.
    pub fn put(&mut self, bytes: &[u8]) -> Result<(), Error> {
        let mut at = 0usize;

        while at < bytes.len() {
            let left = &bytes[at..];

            at += again(|| #[unsafe(ffi)] send(self.0, left as *const u8, left.len(), QUIET))?
                as usize;
        }

        Ok(())
    }

    // Tells the other end that no more comes. What it sends can still be read.
    pub fn done(&mut self) -> Result<(), Error> {
        checked(#[unsafe(ffi)] end(self.0, 1))?;
        Ok(())
    }
}

impl Drop for Tcp {
    fn drop(&mut self) {
        #[unsafe(ffi)]
        shut(self.0);
    }
}

// Waits for connections.
pub struct Listener(Tcp);

impl Listener {
    // Listens at a place such as `127.0.0.1:80`, or `:80` for all networks. Port 0 is any free
    // one.
    pub fn new(place: &str) -> Result<Self, Error> {
        let socket = opened(place, true)?;

        checked(#[unsafe(ffi)] listen(socket.0, 128))?;
        Ok(Self(socket))
    }

    pub fn port(&self) -> Result<u16, Error> {
        // All kinds of addresses have the port behind two bytes, the higher byte first.
        let mut at = [0u8; 128];
        let mut size = 128u32;

        checked(
            #[unsafe(ffi)]
            getsockname((self.0).0, &mut at as *mut u8, &mut size as *mut u32),
        )?;
        Ok((at[2] as u16) << 8 | at[3] as u16)
    }

    // Waits for the next connection.
    pub fn accept(&self) -> Result<Tcp, Error> {
        let file = again(
            || #[unsafe(ffi)]
            accept4((self.0).0, ptr::null_mut::<u8>(), ptr::null_mut::<u32>(), OWN),
        )?;

        Ok(Tcp(file))
    }
}

// A socket for `place`, at the first of its addresses that works.
fn opened(place: &str, serves: bool) -> Result<Tcp, Error> {
    let mut colon = place.len();

    while colon > 0 && place.bytes()[colon - 1] != ':' {
        colon -= 1;
    }

    if colon == 0 {
        return Err(Error::INVALID);
    }

    let name = place.sub(0, colon - 1);
    let host = ended(name.strip_start("[").or(name).strip_end("]").or(name))?;
    let port = ended(place.sub(colon, place.len()))?;
    let want = Info {
        flags: serves as i32,
        family: 0,
        kind: HOW.0,
        protocol: 0,
        size: 0,
        at: ptr::null::<u8>(),
        name: ptr::null::<u8>(),
        next: ptr::null::<Info>(),
    };
    let mut all = ptr::null::<Info>();
    let mut result: Result<Tcp, Error> = Err(Error::MISSING);

    #[unsafe(mem, ffi)]
    {
        let found = getaddrinfo(
            if name.empty() { ptr::null::<u8>() } else { host.bytes() as *const u8 },
            port.bytes() as *const u8,
            &want as *const Info,
            &mut all as *mut *const Info,
        );

        if found != 0 {
            return result;
        }

        let mut next = all;

        while next as usize != 0 && result.err() {
            result = tried(&*next, serves);
            next = (*next).next;
        }

        freeaddrinfo(all);
    }

    result
}

fn tried(x: &Info, serves: bool) -> Result<Tcp, Error> {
    #[unsafe(ffi)]
    {
        let s = Tcp(checked(socket(x.family, x.kind | OWN, x.protocol))?);
        let yes = 1i32;

        checked(
            if serves {
                setsockopt(s.0, HOW.1, HOW.2, &yes as *const i32, 4);
                bound(s.0, x.at, x.size)
            } else {
                connected(s.0, x.at, x.size)
            },
        )?;
        Ok(s)
    }
}
