// Connections and datagrams in the network. A place is a text, `name:port`, such as
// `example.org:80` or `[::1]:80`, and `:80` is all networks of this computer.

#![when(os != "wasi")]

use alloc::{Str, Vec};
use sys::{copied, ended, host::net as host, Error};

// A socket of the system, which closes when it ends.
struct Owned(host::Socket);

impl Drop for Owned {
    fn drop(&mut self) {
        host::close(self.0);
    }
}

// Calls `f` with each address of `place`, until one call does what it is for. The error is that of
// the last one.
fn tried<F: fn(i32, i32, &[u8]) -> Result<(), Error>>(
    place: &str,
    udp: bool,
    serves: bool,
    f: F,
) -> Result<(), Error> {
    let mut colon = place.len();

    while colon > 0 && place.bytes()[colon - 1] != ':' {
        colon -= 1;
    }

    if colon == 0 {
        return Err(Error::INVALID);
    }

    let name = place.sub(0, colon - 1);
    let name = ended(name.strip_start("[").or(name).strip_end("]").or(name))?;
    let port = ended(place.sub(colon, place.len()))?;
    let mut f = f;
    let mut result: Result<(), Error> = Err(Error::MISSING);

    #[unsafe(mem)]
    {
        let name = if name.len() == 1 { 0 as usize as *const u8 } else { name.bytes() as *const u8 };

        host::resolve(name, port.bytes() as *const u8, udp, serves, |family, protocol, at| {
            result = f(family, protocol, at);
            result.ok()
        })?;
    }

    result
}

// A socket for the first address of `place` that `f` can do its work with.
fn opened<F: fn(host::Socket, &[u8]) -> Result<(), Error>>(
    place: &str,
    udp: bool,
    serves: bool,
    f: F,
) -> Result<Owned, Error> {
    let mut found: Option<Owned> = None;
    let mut f = f;

    tried(place, udp, serves, |family, protocol, at| {
        let s = Owned(host::socket(family, udp, protocol)?);

        f(s.0, at)?;
        found = Some(s);
        Ok(())
    })?;

    Ok(found.get())
}

// An address as a text, such as `127.0.0.1:80` or `[::1]:80`, or without the port.
fn text(at: &[u8], whole: bool) -> Result<Str, Error> {
    let mut name = [0u8; 128];
    let mut port = [0u8; 16];

    host::numbers(at, &mut name, &mut port)?;

    let name = #[unsafe(mem)] copied(&name as *const u8);

    if !whole {
        return Ok(name);
    }

    let six = name.bytes().has(&':');
    let mut all = Str::from(if six { "[" } else { "" });

    all += &*name;
    all += if six { "]:" } else { ":" };
    all += &*#[unsafe(mem)] copied(&port as *const u8);
    Ok(all)
}

// The port of this end. All kinds of addresses have it behind two bytes, the higher byte first.
fn port_of(s: &Owned) -> Result<u16, Error> {
    let mut at = [0u8; 128];

    host::name(s.0, false, &mut at)?;
    Ok((at[2] as u16) << 8 | at[3] as u16)
}

// Whether a read or a write failed because it took longer than its `limit`.
pub fn late(e: Error) -> bool {
    e.code() == host::LATE
}

// The addresses of a name, such as `127.0.0.1` for `localhost`.
pub fn lookup(name: &str) -> Result<Vec<Str>, Error> {
    let name = ended(name)?;
    let mut all = Vec::new();

    #[unsafe(mem)]
    host::resolve(name.bytes() as *const u8, 0 as usize as *const u8, false, false, |_, _, at| {
        if let Ok(x) = text(at, false) {
            all.push(x);
        }

        false
    })?;

    Ok(all)
}

// A connection that loses nothing and keeps the order.
pub struct Tcp(Owned);

impl Tcp {
    // Connects to a server.
    pub fn new(place: &str) -> Result<Self, Error> {
        Ok(Tcp(opened(place, false, false, host::connect)?))
    }

    // Waits for bytes, and returns how many came. 0 means that the other end is done.
    pub fn read(&mut self, to: &mut [u8]) -> Result<usize, Error> {
        let (n, _) = host::take(self.0.0, to, &mut [])?;

        Ok(n)
    }

    // Sends all of `bytes`.
    pub fn put(&mut self, bytes: &[u8]) -> Result<(), Error> {
        let mut at = 0usize;

        while at < bytes.len() {
            at += host::give(self.0.0, &bytes[at..], &[])?;
        }

        Ok(())
    }

    // Tells the other end that no more comes. What it sends can still be read.
    pub fn done(&mut self) -> Result<(), Error> {
        host::done(self.0.0)
    }

    // The address of the other end.
    pub fn peer(&self) -> Result<Str, Error> {
        let mut at = [0u8; 128];
        let size = host::name(self.0.0, true, &mut at)?;

        text(&at[..size], true)
    }

    // A `read` or a `put` that takes longer than `nanos` fails, so that `late` is true of the
    // error. 0 is no limit, which is the usual.
    pub fn limit(&mut self, nanos: u64) -> Result<(), Error> {
        host::limit(self.0.0, nanos)
    }
}

// Waits for connections.
pub struct Listener(Owned);

impl Listener {
    // Listens at a place such as `127.0.0.1:80`. Port 0 is any free one.
    pub fn new(place: &str) -> Result<Self, Error> {
        Ok(Listener(opened(place, false, true, host::serve)?))
    }

    pub fn port(&self) -> Result<u16, Error> {
        port_of(&self.0)
    }

    // Waits for the next connection.
    pub fn accept(&self) -> Result<Tcp, Error> {
        Ok(Tcp(Owned(host::accept(self.0.0)?)))
    }
}

// Datagrams, which may get lost or change their order, but stay whole.
pub struct Udp(Owned);

impl Udp {
    // At a place such as `127.0.0.1:0`, where others can send to.
    pub fn new(place: &str) -> Result<Self, Error> {
        Ok(Udp(opened(place, true, true, host::bind)?))
    }

    pub fn port(&self) -> Result<u16, Error> {
        port_of(&self.0)
    }

    // Sends one datagram to `place`.
    pub fn send(&mut self, bytes: &[u8], place: &str) -> Result<(), Error> {
        let s = self.0.0;

        tried(place, true, false, |_, _, at| {
            host::give(s, bytes, at)?;
            Ok(())
        })
    }

    // Waits for a datagram, and returns how many of its bytes are in `to`, and where it came from.
    // What has no room in `to` is lost.
    pub fn recv(&mut self, to: &mut [u8]) -> Result<(usize, Str), Error> {
        let mut at = [0u8; 128];
        let (n, size) = host::take(self.0.0, to, &mut at)?;

        Ok((n, text(&at[..size], true)?))
    }

    // As `Tcp::limit`, for `send` and `recv`.
    pub fn limit(&mut self, nanos: u64) -> Result<(), Error> {
        host::limit(self.0.0, nanos)
    }
}
