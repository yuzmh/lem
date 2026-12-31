use alloc::fmt;
use std::{
    net::{Listener, Tcp},
    rand,
    rand::Rand,
    sys::Error,
    time,
};

#[test]
fn clocks() {
    let start = time::now();

    time::sleep(5 * time::MS);

    let took = time::now() - start;

    assert!(took >= 5 * time::MS && took < 5 * time::SEC);
    assert!(time::unix() / time::SEC > 1700000000);
}

#[test]
fn numbers() {
    let mut a = Rand::from(1);
    let mut b = Rand::from(1);
    let mut seen = [0u32; 6];

    for i in 0..6000 {
        let n = a.below(6);

        same!(n, b.below(6));
        seen[n as usize] += 1;

        let x = a.float();

        assert!(x >= 0.0 && x < 1.0 && x == b.float());
    }

    for n in &seen {
        assert!(*n > 800 && *n < 1200);
    }

    let mut all = [1, 2, 3, 4, 5, 6, 7, 8];

    a.shuffle(&mut all);
    all.sort();
    same!(all, [1, 2, 3, 4, 5, 6, 7, 8]);
    assert!(Rand::new().next() != Rand::new().next());

    let mut bytes = [0u8; 600];

    rand::secret(&mut bytes).get();
    assert!(bytes[590..] != [0u8; 10][..]);
}

#[test]
#[when(os == "linux")]
fn connections() {
    let server = Listener::new("127.0.0.1:0").get();
    let place = fmt!("127.0.0.1:", server.port().get());
    let mut client = Tcp::new(&place).get();
    let mut other = server.accept().get();
    let mut to = [0u8; 16];

    client.put("hello".bytes()).get();
    client.done().get();
    same!(other.read(&mut to).get(), 5);
    same!(to[..5], "hello".bytes()[..]);
    same!(other.read(&mut to).get(), 0);
    same!(Tcp::new("no port").error(), Some(Error::INVALID));
}
