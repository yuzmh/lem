use std::{dir, path};

// The same text with the separator of the system.
fn same_path(got: &str, want: &str) {
    same!(got.len(), want.len());

    for i in 0..got.len() {
        assert!(got.bytes()[i] == want.bytes()[i] || path::issep(got.bytes()[i]));
    }
}

#[test]
fn joins() {
    same_path(&path::join("a", "b"), "a/b");
    same_path(&path::join("a/", "b"), "a/b");
    same_path(&path::join("", "b"), "b");
    same_path(&path::join("a", ""), "a");
    same_path(&path::join("a", "/b"), "/b");
}

#[test]
fn parts() {
    same!(path::name("a/b/c.tar.gz"), "c.tar.gz");
    same!(path::stem("a/b/c.tar.gz"), "c.tar");
    same!(path::ext("a/b/c.tar.gz"), "gz");
    same!(path::name("a/b/"), "b");
    same!(path::name("/"), "");
    same!(path::name(""), "");
    same!(path::name(".."), "..");
    same!(path::ext(".."), "");
    same!(path::stem(".."), "..");
    same!(path::ext(".bashrc"), "");
    same!(path::stem(".bashrc"), ".bashrc");
    same!(path::ext("a."), "");
    same!(path::stem("a."), "a");
    same!(path::ext("a.b/c"), "");
    same!(path::parent("a/b/c"), "a/b");
    same!(path::parent("a//b//"), "a");
    same!(path::parent("/a"), "/");
    same!(path::parent("/"), "");
    same!(path::parent("a"), "");
}

#[test]
fn absolute() {
    let here = dir::here().get();

    same!(path::full("").get(), here);
    same!(path::full(".").get(), here);
    same!(path::full("a/./b/../c/").get(), path::join(&here, &path::join("a", "c")));
    same!(path::parent(&path::full("x/..").get()), path::parent(&here));
    same!(path::full(&path::full("a").get()).get(), path::full("a").get());
}

#[test]
#[when(unix)]
fn roots() {
    same!(&*path::full("/a/../../b/.").get(), "/b");
    same!(&*path::full("//").get(), "/");
    same!(&*path::join("a", "b\\c"), "a/b\\c");
}

#[test]
#[when(os == "windows")]
fn drives() {
    same!(path::name("C:\\a\\b.txt"), "b.txt");
    same!(path::parent("C:\\a"), "C:\\");
    same!(path::parent("C:\\"), "");
    same!(path::name("C:"), "");
    same!(&*path::join("C:", "a"), "C:a");
    same!(&*path::join("C:\\x", "\\a"), "C:\\a");
    same!(&*path::join("\\\\s\\h\\x", "\\a"), "\\\\s\\h\\a");
    same!(&*path::join("C:\\x", "D:a"), "D:a");
    same!(&*path::full("C:/a/b/../c").get(), "C:\\a\\c");
    same!(&*path::full("\\\\server\\share\\a\\..\\b").get(), "\\\\server\\share\\b");
    same!(path::name("\\\\server\\share"), "");
}
