
#![when(os != "wasi")]
use alloc::{Str, Vec};
use std::{io::{Buffered, Stream}, net::{self, Listener, Tcp, Udp}, thread, time};

fn place(port: u16) -> Str {
    alloc::fmt!("127.0.0.1:", port)
}

// Reads until the other end is done.
fn all(from: &mut Tcp) -> Vec<u8> {
    let mut got = Vec::new();
    let mut part = [0u8; 4096];

    loop {
        let n = from.read(&mut part).expect("a read");

        if n == 0 {
            return got;
        }

        got.extend(&part[..n]);
    }
}

#[test]
fn a_server_and_its_client() {
    let server = Listener::new("127.0.0.1:0").expect("a server");
    let port = server.port().get();

    assert!(port != 0);

    let large = Vec::repeat(7u8, 3000000);

    thread::both(
        || {
            let mut client = server.accept().expect("a client");

            assert!(client.peer().get().strip_start("127.0.0.1:").some());

            let got = all(&mut client);

            client.put(&got).expect("sent back");
        },
        || {
            let mut to = Tcp::new(&place(port)).expect("a connection");

            same!(&*to.peer().get(), &*place(port));
            to.put(&large).expect("sent");
            to.done().expect("done");
            assert!(all(&mut to) == large);
        },
    );
}

#[test]
fn places_that_cannot_be() {
    assert!(Tcp::new("127.0.0.1").err());
    assert!(Tcp::new("127.0.0.1:x").err());
    assert!(Listener::new("127.0.0.1").err());
    assert!(Udp::new("1.2.3.4:0").err());

    // Nobody listens at a port that was just given back.
    let port = {
        let server = Listener::new("127.0.0.1:0").expect("a server");

        server.port().get()
    };

    assert!(Tcp::new(&place(port)).err());
}

#[test]
fn a_cut_connection_is_an_error() {
    let server = Listener::new("127.0.0.1:0").expect("a server");
    let mut to = Tcp::new(&place(server.port().get())).expect("a connection");

    {
        let _client = server.accept().expect("a client");
    }

    let part = [0u8; 4096];
    let mut failed = false;

    for _ in 0..1000 {
        if to.put(&part).err() {
            failed = true;
            break;
        }

        time::sleep(time::MS);
    }

    assert!(failed);
}

#[test]
fn a_read_can_give_up() {
    let server = Listener::new("127.0.0.1:0").expect("a server");
    let mut to = Tcp::new(&place(server.port().get())).expect("a connection");
    let mut client = server.accept().expect("a client");
    let mut part = [0u8; 16];

    to.limit(20 * time::MS).expect("a limit");

    let start = time::now();

    match to.read(&mut part) {
        Err(e) => assert!(net::late(e)),
        Ok(_) => panic!(),
    }

    assert!(time::now() - start >= 10 * time::MS);

    // What comes in time still arrives.
    client.put("in time".bytes()).expect("sent");
    same!(to.read(&mut part).expect("a read"), 7);
    to.limit(0).expect("no limit");
}

#[test]
fn datagrams() {
    let mut a = Udp::new("127.0.0.1:0").expect("a socket");
    let mut b = Udp::new("127.0.0.1:0").expect("a socket");
    let (to_a, to_b) = (place(a.port().get()), place(b.port().get()));
    let mut part = [0u8; 16];

    a.limit(5 * time::SEC).expect("a limit");
    b.limit(5 * time::SEC).expect("a limit");
    a.send("ping".bytes(), &to_b).expect("sent");

    let (n, from) = b.recv(&mut part).expect("a datagram");

    assert!(part[..n] == *"ping".bytes());
    same!(&*from, &*to_a);
    b.send("a long answer that does not fit".bytes(), &from).expect("sent");

    let (n, from) = a.recv(&mut part).expect("a datagram");

    assert!(n == 16 && part[..] == *"a long answer th".bytes());
    same!(&*from, &*to_b);
    a.send(&[], &to_b).expect("sent");

    let (n, _) = b.recv(&mut part).expect("an empty one");

    same!(n, 0);
    b.limit(20 * time::MS).expect("a limit");

    match b.recv(&mut part) {
        Err(e) => assert!(net::late(e)),
        Ok(_) => panic!(),
    }
}

#[test]
fn names_have_addresses() {
    let all = net::lookup("localhost").expect("this computer");

    assert!(all.iter().any(|x| **x == *"127.0.0.1" || **x == *"::1"));
    same!(&*net::lookup("127.0.0.1").get()[0], "127.0.0.1");
    assert!(net::lookup("no.such.name.invalid").err());
    assert!(net::lookup("a\0b").err());
}

#[test]
fn a_connection_by_lines() {
    let server = Listener::new("127.0.0.1:0").get();
    let place = place(server.port().get());

    thread::both(
        || {
            let mut c = Buffered::new(server.accept().get());
            let mut n = 0;

            // Lines that have come are not lost when an answer is written.
            while let Some(line) = c.line().get() {
                let answer = fmt!("got ", line, "\n");

                c.put(answer.bytes()).get();
                n += 1;

                if n == 3 {
                    break;
                }
            }
        },
        || {
            let mut c = Buffered::new(Tcp::new(&place).get());

            c.put("a\nb\nc\n".bytes()).get();

            for want in &["got a", "got b", "got c"] {
                same!(c.line().get(), Some(*want));
            }
        },
    );
}
