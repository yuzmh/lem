// Checks that `all` gives exactly `want`.
fn gives<G: Iter<&str>>(all: G, want: &[&str]) {
    let mut n = 0usize;

    for x in all {
        same!(x, want[n]);
        n += 1;
    }

    same!(n, want.len());
}

#[test]
fn many_parts() {
    same!("key=value".cut("="), Some(("key", "value")));
    same!("key=value".cut(":"), None);
    gives("a,b,,c,".split(","), &["a", "b", "", "c", ""]);
    gives("".split(","), &[""]);
    gives("a->b".split("->"), &["a", "b"]);
    gives("one\ntwo\r\n\nthree\n".lines(), &["one", "two", "", "three"]);
    gives("  one two\n three ".words(), &["one", "two", "three"]);
}
