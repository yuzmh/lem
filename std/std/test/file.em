use alloc::{fmt, Str, Vec};
use std::{dir, file, file::File, path, sys::Error, time};

#[test]
fn whole() {
    let here = dir::temp().get();
    let a = path::join(&here, "a.txt");
    let b = path::join(&here, "b.txt");

    assert!(!file::exists(&a));
    file::write(&a, "one\r\ntwo\n\nlast".bytes()).get();
    assert!(file::exists(&a));
    same!(&*file::text(&a).get(), "one\r\ntwo\n\nlast");

    file::rename(&a, &b).get();
    assert!(!file::exists(&a));
    same!(file::read(&b).get().len(), 14);

    // A file with the new name is replaced.
    file::write(&a, "new".bytes()).get();
    file::rename(&a, &b).get();
    same!(&*file::text(&b).get(), "new");

    file::remove(&b).get();
    assert!(!file::exists(&b));
    same!(file::remove(&b).error(), Some(Error::MISSING));
}

#[test]
fn lines() {
    let here = dir::temp().get();
    let path = path::join(&here, "a.txt");

    file::write(&path, "one\r\ntwo\n\nlast".bytes()).get();

    let mut f = File::open(&path).get();

    same!(f.size().get(), 14);

    for want in &["one", "two", "", "last"] {
        same!(f.line().get(), Some(*want));
    }

    same!(f.line().get(), None);
    f.seek(5).get();
    same!(f.line().get(), Some("two"));
    same!(f.size().get(), 14);
    same!(f.rest().get().len(), 5);
}

#[test]
fn long_lines() {
    let here = dir::temp().get();
    let path = path::join(&here, "long");
    let long = Str::from(&*Str::lossy(&Vec::repeat('x' as u8, 100000)));

    {
        let mut f = File::create(&path).get();

        for i in 0..5000u32 {
            write!(&mut f, "line ", i, "\n");
        }

        f.put(long.bytes()).get();
        f.put("\nend\n".bytes()).get();
        f.flush().get();
    }

    let mut f = File::open(&path).get();

    for i in 0..5000u32 {
        same!(f.line().get(), Some(&*fmt!("line ", i)));
    }

    same!(f.line().get().get().len(), 100000);
    same!(f.line().get(), Some("end"));
    same!(f.line().get(), None);
}

#[test]
fn not_utf8() {
    let here = dir::temp().get();
    let path = path::join(&here, "x");

    file::write(&path, &[255, 10]).get();
    same!(file::text(&path).error(), Some(Error::INVALID));
    same!(File::open(&path).get().line().error(), Some(Error::INVALID));
}

#[test]
fn blocks() {
    let here = dir::temp().get();
    let path = path::join(&here, "x");
    let mut all = Vec::with(100000);

    for i in 0..100000u32 {
        all.push((i % 251) as u8);
    }

    // Parts that are smaller and larger than what a file keeps.
    {
        let mut f = File::create(&path).get();

        f.put(&all[..10]).get();
        f.put(&all[10..50000]).get();
        f.put(&all[50000..50001]).get();
        f.put(&all[50001..]).get();
    }

    assert!(file::read(&path).get()[..] == all[..]);

    let mut f = File::open(&path).get();
    let mut to = Vec::repeat(0u8, 40000);
    let mut got = Vec::new();

    for size in &[1usize, 16384, 7, 40000, 40000, 40000] {
        let n = f.read(&mut to[..*size]).get();

        got.extend(&to[..n]);
    }

    assert!(got[..] == all[..]);
    same!(f.read(&mut to).get(), 0);
}

#[test]
fn mixed() {
    let here = dir::temp().get();
    let path = path::join(&here, "x");

    file::write(&path, "0123456789".bytes()).get();

    {
        let mut f = File::append(&path).get();

        write!(&mut f, "ab");
        f.flush().get();
    }

    same!(&*file::text(&path).get(), "0123456789ab");

    // A file that was opened to be read cannot be written, which `flush` tells.
    let mut f = File::open(&path).get();
    let mut to = [0u8; 2];

    same!(f.read(&mut to).get(), 2);
    write!(&mut f, "x");
    assert!(f.flush().err());

    let mut f = File::create(&path).get();

    write!(&mut f, "abcdef");
    f.seek(2).get();
    write!(&mut f, "XY");
    same!(f.size().get(), 6);
    f.seek(0).get();
    f.flush().get();
    same!(&*file::text(&path).get(), "abXYef");
}

#[test]
fn copies() {
    let here = dir::temp().get();
    let a = path::join(&here, "a");
    let b = path::join(&here, "b");
    let all = Vec::repeat(7u8, 300000);

    file::write(&a, &all).get();
    file::write(&b, "was here".bytes()).get();
    file::copy(&a, &b).get();
    assert!(file::read(&b).get()[..] == all[..]);

    // A copy of a file to itself would empty it.
    assert!(file::copy(&a, &a).err());
    same!(file::read(&a).get().len(), 300000);
    same!(file::copy(&path::join(&here, "none"), &b).error(), Some(Error::MISSING));
}

#[test]
fn infos() {
    let here = dir::temp().get();
    let a = path::join(&here, "a");

    file::write(&a, "12345".bytes()).get();

    let x = file::info(&a).get();
    let now = time::unix();

    same!(x.size, 5);
    same!(x.kind, file::Kind::File);
    assert!(x.writable);
    assert!(x.modified <= now + 5 * time::SEC && x.modified + 600 * time::SEC > now);
    assert!(x.accessed + 600 * time::SEC > now);
    same!(file::info(&here).get().kind, file::Kind::Folder);
    same!(file::info(&path::join(&here, "none")).error(), Some(Error::MISSING));
}

#[test]
fn temps() {
    let path;

    {
        let a = file::temp().get();
        let b = file::temp().get();

        differ!(&*a, &*b);
        same!(file::info(&a).get().size, 0);
        file::write(&a, "x".bytes()).get();
        path = Str::from(&a);
    }

    assert!(!file::exists(&path));
}

#[test]
fn texts_that_are_not_ascii() {
    let here = dir::temp().get();
    let a = path::join(&here, "d\u{e9}j\u{e0} \u{2603} \u{1f34b}.txt");

    file::write(&a, "x".bytes()).get();
    same!(&*file::text(&a).get(), "x");

    let names = dir::list(&here).get();

    assert!(names.len() == 1 && *names[0] == *path::name(&a));
}

#[test]
fn errors() {
    same!(File::open("out/there/is/none").error(), Some(Error::MISSING));
    same!(file::read("a\0b").error(), Some(Error::INVALID));
    assert!(!file::exists("a\0b"));
    same!(&*fmt!(Error::MISSING), "No such file or directory");
}
