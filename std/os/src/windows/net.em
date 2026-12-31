// The network. Its functions are in `ws2_32`, which the linker does not get, so it is loaded at
// the first use: a program without a network does not have it at all.

#![when(os == "windows")]

use alloc::Box;

pub use addr::{each, lookup, text};

pub type Socket = usize;

// What a read or a write that took too long fails with: `WSAETIMEDOUT`.
pub const LATE: i32 = 10060;

#[repr(c)]
struct Info {
    flags: i32,
    family: i32,
    kind: i32,
    protocol: i32,
    size: usize,
    name: *const u8,
    at: *const u8,
    next: *const Info,
}

struct Winsock {
    startup: fn(u16, *mut u64) -> i32,
    last: fn() -> i32,
    socket: fn(i32, i32, i32) -> usize,
    close: fn(usize) -> i32,
    connect: fn(usize, *const u8, i32) -> i32,
    bind: fn(usize, *const u8, i32) -> i32,
    listen: fn(usize, i32) -> i32,
    accept: fn(usize, *mut u8, *mut i32) -> usize,
    send: fn(usize, *const u8, i32, i32) -> i32,
    recv: fn(usize, *mut u8, i32, i32) -> i32,
    sendto: fn(usize, *const u8, i32, i32, *const u8, i32) -> i32,
    recvfrom: fn(usize, *mut u8, i32, i32, *mut u8, *mut i32) -> i32,
    shutdown: fn(usize, i32) -> i32,
    getsockname: fn(usize, *mut u8, *mut i32) -> i32,
    getpeername: fn(usize, *mut u8, *mut i32) -> i32,
    setsockopt: fn(usize, i32, i32, *const u32, i32) -> i32,
    getaddrinfo: fn(*const u8, *const u8, *const Info, *mut *const Info) -> i32,
    freeaddrinfo: fn(*const Info),
    getnameinfo: fn(*const u8, i32, *mut u8, u32, *mut u8, u32, i32) -> i32,
}

extern "C" {
    fn LoadLibraryA(name: *const u8) -> usize;
    fn GetProcAddress(library: usize, name: *const u8) -> usize;
    fn SetHandleInformation(handle: usize, mask: u32, value: u32) -> i32;
}

// The function `name` of `library`, of the type `F`.
#[unsafe(mem)]
fn find<F>(library: usize, name: &str) -> F {
    #[unsafe(mem, ffi)]
    {
        let at = GetProcAddress(library, name as *const u8);

        assert!(at != 0);
        (&at as *const usize as *const F).read()
    }
}

fn load() -> Winsock {
    #[unsafe(mem, ffi)]
    {
        let dll = LoadLibraryA("ws2_32.dll\0" as *const u8);

        assert!(dll != 0);

        let all = Winsock {
            startup: find(dll, "WSAStartup\0"),
            last: find(dll, "WSAGetLastError\0"),
            socket: find(dll, "socket\0"),
            close: find(dll, "closesocket\0"),
            connect: find(dll, "connect\0"),
            bind: find(dll, "bind\0"),
            listen: find(dll, "listen\0"),
            accept: find(dll, "accept\0"),
            send: find(dll, "send\0"),
            recv: find(dll, "recv\0"),
            sendto: find(dll, "sendto\0"),
            recvfrom: find(dll, "recvfrom\0"),
            shutdown: find(dll, "shutdown\0"),
            getsockname: find(dll, "getsockname\0"),
            getpeername: find(dll, "getpeername\0"),
            setsockopt: find(dll, "setsockopt\0"),
            getaddrinfo: find(dll, "getaddrinfo\0"),
            freeaddrinfo: find(dll, "freeaddrinfo\0"),
            getnameinfo: find(dll, "getnameinfo\0"),
        };
        // Version 2.2, and room for its `WSADATA`.
        let mut data = [0u64; 64];

        assert!((all.startup)(0x202, &mut data as *mut u64) == 0);
        all
    }
}

fn winsock() -> &Winsock {
    static ALL: Atomic<usize> = Atomic::new(0);

    let mut at = ALL.load(Acquire);

    if at == 0 {
        // Another thread may load it too, and only the first one is kept.
        let new = Box::new(load()).leak() as usize;

        at = ALL.cas(0, new, AcqRel);

        #[unsafe(mem)]
        if at == 0 {
            at = new;
        } else {
            let _ = Box::own(new as *mut Winsock);
        }
    }

    #[unsafe(mem)]
    &*(at as *const Winsock)
}

// What a function of the sockets returned, or why it failed if that is -1.
fn status(result: i32) -> Result<i32, Error> {
    if result == -1 { Err(Error::new((winsock().last)())) } else { Ok(result) }
}

// A new socket, which programs that this one starts do not get.
fn taken(s: usize) -> Result<Socket, Error> {
    // `INVALID_SOCKET`.
    if s == usize::MAX {
        return Err(Error::new((winsock().last)()));
    }

    // `HANDLE_FLAG_INHERIT`.
    #[unsafe(ffi)]
    SetHandleInformation(s, 1, 0);
    Ok(s)
}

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
    let ws = winsock();
    let want = Info {
        flags: serves as i32,
        family: 0,
        kind: if udp { 2 } else { 1 },
        protocol: 0,
        size: 0,
        name: 0 as usize as *const u8,
        at: 0 as usize as *const u8,
        next: 0 as usize as *const Info,
    };
    let mut all = 0 as usize as *const Info;
    let mut f = f;

    #[unsafe(mem)]
    {
        if (ws.getaddrinfo)(name, port, &want as *const Info, &mut all as *mut *const Info) != 0 {
            return Err(Error::MISSING);
        }

        let mut next = all;

        while next as usize != 0 {
            let x = &*next;

            if f(x.family, x.protocol, __slice(x.at, x.size)) {
                break;
            }

            next = x.next;
        }

        (ws.freeaddrinfo)(all);
    }

    Ok(())
}

pub fn socket(family: i32, udp: bool, protocol: i32) -> Result<Socket, Error> {
    taken((winsock().socket)(family, if udp { 2 } else { 1 }, protocol))
}

pub fn close(s: Socket) {
    (winsock().close)(s);
}

pub fn connect(s: Socket, at: &[u8]) -> Result<(), Error> {
    status((winsock().connect)(s, at as *const u8, at.len() as i32))?;
    Ok(())
}

pub fn bind(s: Socket, at: &[u8]) -> Result<(), Error> {
    status((winsock().bind)(s, at as *const u8, at.len() as i32))?;
    Ok(())
}

// Listens at `at`. A port where a connection has just ended is free on Windows, and its option
// for that would let others take one that is in use.
pub fn serve(s: Socket, at: &[u8]) -> Result<(), Error> {
    bind(s, at)?;
    status((winsock().listen)(s, 128))?;
    Ok(())
}

pub fn accept(s: Socket) -> Result<Socket, Error> {
    taken((winsock().accept)(s, 0 as usize as *mut u8, 0 as usize as *mut i32))
}

// Sends to the other end, or to `to` if that is not empty, and returns how many bytes went.
pub fn give(s: Socket, from: &[u8], to: &[u8]) -> Result<usize, Error> {
    let ws = winsock();
    let (bytes, size) = (from as *const u8, from.len().min(1 << 30) as i32);
    let n = if to.len() == 0 {
        (ws.send)(s, bytes, size, 0)
    } else {
        (ws.sendto)(s, bytes, size, 0, to as *const u8, to.len() as i32)
    };

    Ok(status(n)? as usize)
}

// Waits for bytes, and returns how many came, and how long the address is that they came from, if
// `from` is not empty.
pub fn take(s: Socket, to: &mut [u8], from: &mut [u8]) -> Result<(usize, usize), Error> {
    let ws = winsock();
    let (bytes, room) = (to as *mut u8, to.len().min(1 << 30));
    let mut size = from.len() as i32;
    let n = if from.len() == 0 {
        (ws.recv)(s, bytes, room as i32, 0)
    } else {
        (ws.recvfrom)(s, bytes, room as i32, 0, from as *mut u8, &mut size as *mut i32)
    };

    // A datagram that is cut off fills all the room: `WSAEMSGSIZE`.
    if n == -1 && (ws.last)() == 10040 {
        return Ok((room, size as usize));
    }

    Ok((status(n)? as usize, size as usize))
}

pub fn done_writing(s: Socket) -> Result<(), Error> {
    // SD_SEND.
    status((winsock().shutdown)(s, 1))?;
    Ok(())
}

// Writes the address of this end, or of the other one, to `to`, and returns how long it is.
pub fn name(s: Socket, other: bool, to: &mut [u8]) -> Result<usize, Error> {
    let ws = winsock();
    let at = to as *mut u8;
    let mut size = to.len() as i32;
    let got = &mut size as *mut i32;

    status(if other { (ws.getpeername)(s, at, got) } else { (ws.getsockname)(s, at, got) })?;
    Ok(size as usize)
}

// Reads and writes give up after `nanos`, or never for 0.
pub fn limit(s: Socket, nanos: u64) -> Result<(), Error> {
    // In milliseconds, where a part of one counts as a whole one.
    let millis = nanos.div_up(1000000).min(u32::MAX as u64) as u32;
    let ws = winsock();

    // SOL_SOCKET, with SO_SNDTIMEO and SO_RCVTIMEO.
    status((ws.setsockopt)(s, 0xffff, 0x1005, &millis as *const u32, 4))?;
    status((ws.setsockopt)(s, 0xffff, 0x1006, &millis as *const u32, 4))?;
    Ok(())
}

// Writes the host and the port of an address as numbers, each with a zero behind it.
pub fn numbers(at: &[u8], host: &mut [u8], port: &mut [u8]) -> Result<(), Error> {
    // NI_NUMERICHOST and NI_NUMERICSERV.
    let found = (winsock().getnameinfo)(
        at as *const u8,
        at.len() as i32,
        host as *mut u8,
        host.len() as u32,
        port as *mut u8,
        port.len() as u32,
        10,
    );

    if found != 0 { Err(Error::INVALID) } else { Ok(()) }
}
