// Connections and datagrams in the network. A place is a text, `name:port`, such as
// `example.org:80` or `[::1]:80`, and `:80` is all networks of this computer.

#![when(os != "wasi")]

use alloc::Str;
use io::Stream;
use os::{net as native, Error};

// The addresses of a name, such as `127.0.0.1` for `localhost`.
pub use os::net::lookup;

// A socket of the system, which closes when it ends.
struct Owned(native::Socket);

impl Drop for Owned {
    fn drop(&mut self) {
        native::close(self.0);
    }
}

// A socket for the first address of `place` that `f` can do its work with.
fn opened<F: fn(native::Socket, &[u8]) -> Result<(), Error>>(
    place: &str,
    udp: bool,
    serves: bool,
    f: F,
) -> Result<Owned, Error> {
    let mut found: Option<Owned> = None;
    let mut f = f;

    native::each(place, udp, serves, |family, protocol, at| {
        let s = Owned(native::socket(family, udp, protocol)?);

        f(s.0, at)?;
        found = Some(s);
        Ok(())
    })?;

    Ok(found.get())
}

// The port of this end. All kinds of addresses have it behind two bytes, the higher byte first.
fn port_of(s: &Owned) -> Result<u16, Error> {
    let mut at = [0u8; 128];

    native::name(s.0, false, &mut at)?;
    Ok((at[2] as u16) << 8 | at[3] as u16)
}

// Whether a read or a write failed because it took longer than its `limit`.
pub fn late(e: Error) -> bool {
    e.code() == native::LATE
}

// A connection that loses nothing and keeps the order.
pub struct Tcp(Owned);

impl Tcp {
    // Connects to a server.
    pub fn new(place: &str) -> Result<Self, Error> {
        Ok(Tcp(opened(place, false, false, native::connect)?))
    }

    // Tells the other end that no more comes. What it sends can still be read.
    pub fn done(&mut self) -> Result<(), Error> {
        native::done_writing(self.0.0)
    }

    // The address of the other end.
    pub fn peer(&self) -> Result<Str, Error> {
        let mut at = [0u8; 128];
        let size = native::name(self.0.0, true, &mut at)?;

        native::text(&at[..size], true)
    }

    // A `read` or a `put` that takes longer than `nanos` fails, so that `late` is true of the
    // error. 0 is no limit, which is the usual.
    pub fn limit(&mut self, nanos: u64) -> Result<(), Error> {
        native::limit(self.0.0, nanos)
    }
}

// `read` waits for bytes and returns how many came, 0 once the other end is done, and `put` sends
// all of them.
impl Stream for Tcp {
    fn read(&mut self, to: &mut [u8]) -> Result<usize, Error> {
        let (n, _) = native::take(self.0.0, to, &mut [])?;

        Ok(n)
    }

    fn write_some(&mut self, from: &[u8]) -> Result<usize, Error> {
        native::give(self.0.0, from, &[])
    }
}

// Waits for connections.
pub struct Listener(Owned);

impl Listener {
    // Listens at a place such as `127.0.0.1:80`. Port 0 is any free one.
    pub fn new(place: &str) -> Result<Self, Error> {
        Ok(Listener(opened(place, false, true, native::serve)?))
    }

    pub fn port(&self) -> Result<u16, Error> {
        port_of(&self.0)
    }

    // Waits for the next connection.
    pub fn accept(&self) -> Result<Tcp, Error> {
        Ok(Tcp(Owned(native::accept(self.0.0)?)))
    }
}

// Datagrams, which may get lost or change their order, but stay whole.
pub struct Udp(Owned);

impl Udp {
    // At a place such as `127.0.0.1:0`, where others can send to.
    pub fn new(place: &str) -> Result<Self, Error> {
        Ok(Udp(opened(place, true, true, native::bind)?))
    }

    pub fn port(&self) -> Result<u16, Error> {
        port_of(&self.0)
    }

    // Sends one datagram to `place`.
    pub fn send(&mut self, bytes: &[u8], place: &str) -> Result<(), Error> {
        let s = self.0.0;

        native::each(place, true, false, |_, _, at| {
            native::give(s, bytes, at)?;
            Ok(())
        })
    }

    // Waits for a datagram, and returns how many of its bytes are in `to`, and where it came from.
    // What has no room in `to` is lost.
    pub fn recv(&mut self, to: &mut [u8]) -> Result<(usize, Str), Error> {
        let mut at = [0u8; 128];
        let (n, size) = native::take(self.0.0, to, &mut at)?;

        Ok((n, native::text(&at[..size], true)?))
    }

    // As `Tcp::limit`, for `send` and `recv`.
    pub fn limit(&mut self, nanos: u64) -> Result<(), Error> {
        native::limit(self.0.0, nanos)
    }
}
