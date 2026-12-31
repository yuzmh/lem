use alloc::{fmt, Str, Vec};
use std::{
    env, file,
    file::File,
    net::{Listener, Tcp},
    proc::Command,
    rand,
    rand::Rand,
    sys::Error,
    time,
};

// A folder of its own for each test.
fn place(name: &str) -> Str {
    let path = fmt!("out/", name, ".", time::unix());

    file::folder(&path).get();
    path
}

#[test]
fn files() {
    let here = place("files");
    let path = fmt!(&*here, "/a.txt");

    file::write(&path, "one\r\ntwo\n\nlast".bytes()).get();
    assert!(file::exists(&path));
    same!(&*file::text(&path).get(), "one\r\ntwo\n\nlast");

    let mut f = File::open(&path).get();

    same!(f.size().get(), 14);

    for want in &["one", "two", "", "last"] {
        same!(f.line().get(), Some(*want));
    }

    same!(f.line().get(), None);
    f.seek(5).get();
    same!(f.rest().get().len(), 9);

    {
        let mut f = File::append(&path).get();

        write!(&mut f, " and ", 5);
        f.flush().get();
    }

    let other = fmt!(&*here, "/b.txt");

    file::rename(&path, &other).get();
    same!(file::read(&other).get().len(), 20);

    let all = file::list(&here).get();

    assert!(all.len() == 1 && *all[0] == *"b.txt");
    assert!(file::remove(&here).err());
    file::remove(&other).get();
    file::remove(&here).get();
    assert!(!file::exists(&here));
}

#[test]
fn large() {
    let here = place("large");
    let path = fmt!(&*here, "/x");

    file::write(&path, &Vec::repeat(7u8, 100000)).get();
    same!(file::read(&path).get().len(), 100000);
    file::remove(&path).get();
    file::remove(&here).get();
}

#[test]
fn errors() {
    same!(File::open("out/there/is/none").error(), Some(Error::MISSING));
    same!(file::read("a\0b").error(), Some(Error::INVALID));
    same!(&*fmt!(Error::MISSING), "No such file or directory");
}

#[test]
fn environment() {
    assert!(env::args().len() >= 1 && file::exists(&env::args()[0]));
    assert!(env::var("PATH").some() && env::var("LEM_HAS_NO_SUCH").none());
}

#[test]
fn programs() {
    let x = Command::new("echo").arg("a  b").arg("$HOME").output().get();

    same!(x.code, 0);
    same!(&*Str::lossy(&x.bytes), "a  b $HOME\n");
    same!(Command::new("sh").arg("-c").arg("exit 3").run().get(), 3);
    same!(Command::new("sh").arg("-c").arg("kill -9 $$").run().get(), 137);
    same!(Command::new("lem-has-no-such").run().error(), Some(Error::MISSING));

    // More than a pipe holds.
    let x = Command::new("head").arg("-c").arg("300000").arg("/dev/zero").output().get();

    same!(x.bytes.len(), 300000);
}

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
