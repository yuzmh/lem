# The network

Connections with `Tcp`, datagrams with `Udp`, and the addresses of names. They are in `std::net`.

A place is a text, `name:port`, such as `example.org:80` or `[::1]:80`.

```rust
use std::net;

#[test]
fn this_computer() {
    assert!(net::lookup("localhost").is_ok());
}
```

## A client

`Tcp` is a connection that loses nothing. It is a [stream](io.md#streams): `read` waits, and returns
how many bytes came, where 0 means that the other end is done, and `put` sends all.

```rust
use alloc::Str;
use std::{io::Stream, net::Tcp, Error};

fn first(place: &str) -> Result<Str, Error> {
    let mut to = Tcp::new(place)?;
    let mut bytes = [0u8; 1024];

    to.put("HEAD / HTTP/1.0\r\n\r\n".bytes())?;

    let n = to.read(&mut bytes)?;

    Ok(Str::lossy(&bytes[..n]))
}

#[test]
fn needs_a_port() {
    assert!(first("example.org").is_err());
}
```

This does not encrypt anything. For `https`, call a library of C. For lines, wrap the connection in
[`Buffered`](io.md#buffered).

## A server

A `Listener` waits for clients. This one sends back what it gets, to one client after another:

```rust
use std::{io::Stream, net::Listener, Error};

fn serve(place: &str) -> Result<(), Error> {
    let server = Listener::new(place)?;
    let mut bytes = [0u8; 4096];

    loop {
        let mut client = server.accept()?;

        loop {
            let n = client.read(&mut bytes)?;

            if n == 0 {
                break;
            }

            client.put(&bytes[..n])?;
        }
    }
}

#[test]
fn needs_a_port() {
    assert!(serve("127.0.0.1").is_err());
}
```

`127.0.0.1:7000` is only for programs on this computer. `:7000` listens on all networks, so others
can reach it. Port 0 takes a free one, and `port()` tells which. To serve several clients at once,
give each to a [thread](thread.md).

## Functions

| Function               | What it does                                           |
| ---------------------- | ------------------------------------------------------ |
| `Tcp::new(place)`      | connects to the first address that answers             |
| `done()`               | tells the other end that no more comes                 |
| `peer()`               | the address of the other end, such as `127.0.0.1:5000` |
| `limit(nanos)`         | how long `read` and `put` wait at most; 0 is for ever  |
| `Listener::new(place)` | listens                                                |
| `port()`               | the port that it has                                   |
| `accept()`             | waits for a client, and returns its `Tcp`              |
| `Udp::new(place)`      | a socket for datagrams                                 |
| `send(bytes, place)`   | sends one datagram                                     |
| `recv(&mut b)`         | waits for one; how many bytes, and from where          |
| `net::lookup(name)`    | the addresses of a name, as texts                      |
| `net::late(error)`     | whether it failed because of `limit`                   |

All that reach the network return a `Result` with an [`Error`](os.md#errors).

## A time limit

Without a limit, `read` waits as long as it takes. With `limit`, it fails after that many
nanoseconds, and `net::late(error)` is true of its error:

```rust
use std::{io::Stream, net::{self, Listener, Tcp}, time};

#[test]
fn gives_up() {
    let server = Listener::new("127.0.0.1:0").expect("a server");
    let place = alloc::fmt!("127.0.0.1:{}", server.port().get());
    let mut to = Tcp::new(&place).expect("a connection");
    let mut bytes = [0u8; 16];

    to.limit(10 * time::MS).expect("a limit");

    match to.read(&mut bytes) {
        Err(e) => assert!(net::late(e)),
        Ok(_) => panic!(),
    }
}
```

## Datagrams

A `Udp` sends and gets datagrams. Each arrives whole, or not at all, and they can change their
order. `send` names the place, and `recv` tells where one came from.

```rust
use std::net::Udp;

#[test]
fn answered() {
    let mut a = Udp::new("127.0.0.1:0").expect("a socket");
    let mut b = Udp::new("127.0.0.1:0").expect("a socket");
    let to = alloc::fmt!("127.0.0.1:{}", b.port().get());
    let mut bytes = [0u8; 512];

    a.send("ping".bytes(), &to).expect("sent");

    let (n, from) = b.recv(&mut bytes).expect("a datagram");

    b.send(&bytes[..n], &from).expect("sent back");
    same!(a.recv(&mut bytes).expect("the answer").0, 4);
}
```

What has no room in the array of `recv` is lost. `limit` works as for `Tcp`.

## Systems

The network is that of the system: the sockets of Unix, and `ws2_32` on Windows, which a program
loads when it first needs it. It is tested on Linux and, with Wine, on Windows. It compiles for
Apple's systems, the BSDs, Android and Solaris, where it has not run. Haiku needs
`link = network` in [`cask.melo`](../tool/cask.md). WASI cannot open sockets, so a program that uses
`std::net` does not compile for it.

An error of the sockets of Windows is a number of Winsock, which may print without a text.

Next: [Threads](thread.md).
