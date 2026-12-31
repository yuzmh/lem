# The network

On this page: connections with `Tcp`. They are in [`std::net`](sys.md), and only on Linux.

A place is a text, `name:port`, such as `example.org:80` or `[::1]:80`.

## A client

`Tcp` is a connection that loses nothing. `read` waits, and returns how many bytes came; 0 means
that the other end is done.

```rust
use alloc::Str;
use std::{net::Tcp, sys::Error};

fn first(place: &str) -> Result<Str, Error> {
    let mut to = Tcp::new(place)?;
    let mut bytes = [0u8; 1024];

    to.put("HEAD / HTTP/1.0\r\n\r\n".bytes())?;

    let n = to.read(&mut bytes)?;

    Ok(Str::lossy(&bytes[..n]))
}

#[test]
fn needs_a_port() {
    assert!(first("example.org").err());
}
```

This does not encrypt anything. For `https`, call a library of C.

## A server

A `Listener` waits for clients. This one sends back what it gets, to one client after another:

```rust
use std::{net::Listener, sys::Error};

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
    assert!(serve("127.0.0.1").err());
}
```

`127.0.0.1:7000` is only for programs on this computer. `:7000` listens on all networks, so others
can reach it. Port 0 takes a free one, and `server.port()` tells which.

Next: [Threads](thread.md).
