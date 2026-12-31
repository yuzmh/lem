// Places in the network as texts, `name:port`, the same on all systems with sockets.

#![when(os != "wasi")]

use alloc::{Str, Vec};

// Calls `f` with the family, the protocol and the bytes of each address of `place`, until one call
// does what it is for. The error is that of the last one.
pub fn each<F: fn(i32, i32, &[u8]) -> Result<(), Error>>(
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
    let name = c::ended(name.strip_start("[").or(name).strip_end("]").or(name))?;
    let port = c::ended(place.sub(colon, place.len()))?;
    let mut f = f;
    let mut result: Result<(), Error> = Err(Error::MISSING);

    #[unsafe(mem)]
    {
        let name = if name.len() == 1 { 0 as usize as *const u8 } else { name.bytes() as *const u8 };

        net::resolve(name, port.bytes() as *const u8, udp, serves, |family, protocol, at| {
            result = f(family, protocol, at);
            result.ok()
        })?;
    }

    result
}

// An address as a text, such as `127.0.0.1:80` or `[::1]:80`, or without the port.
pub fn text(at: &[u8], whole: bool) -> Result<Str, Error> {
    let mut name = [0u8; 128];
    let mut port = [0u8; 16];

    net::numbers(at, &mut name, &mut port)?;

    let name = #[unsafe(mem)] c::copied(&name as *const u8);

    if !whole {
        return Ok(name);
    }

    let six = name.bytes().has(&':');
    let mut all = Str::from(if six { "[" } else { "" });

    all += &*name;
    all += if six { "]:" } else { ":" };
    all += &*#[unsafe(mem)] c::copied(&port as *const u8);
    Ok(all)
}

// The addresses of a name, such as `127.0.0.1` for `localhost`.
pub fn lookup(name: &str) -> Result<Vec<Str>, Error> {
    let name = c::ended(name)?;
    let mut all = Vec::new();

    #[unsafe(mem)]
    net::resolve(name.bytes() as *const u8, 0 as usize as *const u8, false, false, |_, _, at| {
        if let Ok(x) = text(at, false) {
            all.push(x);
        }

        false
    })?;

    Ok(all)
}
