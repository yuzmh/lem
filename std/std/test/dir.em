use alloc::{fmt, Str, Vec};
use std::{dir, file, path, sys::Error};

#[test]
fn folders() {
    let here = dir::temp().get();
    let deep = path::join(&here, "a/b/c");

    dir::make(&deep).get();
    dir::make(&deep).get();
    assert!(file::exists(&deep));
    file::write(&path::join(&here, "a/f"), "x".bytes()).get();
    same!(dir::make(&path::join(&here, "a/f")).error(), Some(Error::EXISTS));
    assert!(dir::make(&path::join(&here, "a/f/g")).err());

    // Only an empty folder goes by `file::remove`.
    assert!(file::remove(&path::join(&here, "a")).err());

    let names = dir::list(&path::join(&here, "a")).get();

    assert!(names.len() == 2 && *names[0] == *"b" && *names[1] == *"f");

    dir::remove(&path::join(&here, "a")).get();
    same!(dir::list(&here).get().len(), 0);
    same!(dir::list(&path::join(&here, "none")).error(), Some(Error::MISSING));
    same!(dir::remove(&path::join(&here, "none")).error(), Some(Error::MISSING));
}

#[test]
fn walks() {
    let here = dir::temp().get();

    dir::make(&path::join(&here, "b/d")).get();
    file::write(&path::join(&here, "a"), "".bytes()).get();
    file::write(&path::join(&here, "b/c"), "".bytes()).get();
    file::write(&path::join(&here, "e"), "".bytes()).get();

    let mut all = Vec::new();

    for entry in dir::walk(&here) {
        let entry = entry.get();
        let kind = if entry.kind == dir::Kind::Folder { "/" } else { "" };

        all.push(fmt!(entry.path.sub(here.len() + 1, entry.path.len()), kind));
    }

    let want = Vec::of(["a", "b/", "b/c", "b/d/", "e"]);

    same!(all.len(), want.len());

    for i in 0..all.len() {
        // Windows puts `\` between the names.
        let mut got = Str::new();

        for c in all[i].chars() {
            got.push(if path::issep(c as u8) { '/' as u32 } else { c });
        }

        same!(&*got, want[i]);
    }

    let mut wrong = 0;

    for entry in dir::walk(&path::join(&here, "none")) {
        assert!(entry.err());
        wrong += 1;
    }

    same!(wrong, 1);

    // One that is left early is closed.
    for entry in dir::walk(&here) {
        break;
    }
}

#[test]
fn temps() {
    let path;

    {
        let a = dir::temp().get();

        file::write(&path::join(&a, "x"), "x".bytes()).get();
        dir::make(&path::join(&a, "y/z")).get();
        path = Str::from(&a);
    }

    assert!(!file::exists(&path));
}

#[test]
fn current() {
    let here = dir::temp().get();
    let before = dir::here().get();

    dir::go(&here).get();
    file::write("x", "1".bytes()).get();

    let inside = dir::here().get();

    assert!(file::exists(&path::join(&inside, "x")));
    same!(path::name(&inside), path::name(&here));
    same!(path::full("x").get(), path::join(&inside, "x"));
    dir::go(&before).get();
    assert!(dir::go(&path::join(&here, "none")).err());
}

// Only systems like Unix can make a link without more rights.
#[when(unix)]
extern "C" {
    fn symlink(to: *const u8, path: *const u8) -> i32;
}

#[when(unix)]
fn link(to: &str, path: &str) {
    let to = fmt!(to, "\0");
    let path = fmt!(path, "\0");

    assert!(
        #[unsafe(ffi)]
        symlink(to.bytes() as *const u8, path.bytes() as *const u8)
            == 0
    );
}

#[test]
#[when(unix)]
fn links() {
    let here = dir::temp().get();
    let kept = path::join(&here, "kept");
    let gone = path::join(&here, "gone");

    dir::make(&kept).get();
    dir::make(&gone).get();
    file::write(&path::join(&kept, "x"), "x".bytes()).get();
    link(&kept, &path::join(&gone, "to_folder"));
    link("nowhere", &path::join(&gone, "to_nothing"));

    same!(file::info(&path::join(&gone, "to_folder")).get().kind, file::Kind::Link);

    let mut n = 0;

    for entry in dir::walk(&gone) {
        assert!(entry.get().kind == dir::Kind::Link);
        n += 1;
    }

    same!(n, 2);
    dir::remove(&gone).get();
    assert!(file::exists(&path::join(&kept, "x")));
}
