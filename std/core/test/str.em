use core::utf8;

#[test]
fn questions() {
    let s = "hello, world";

    assert!(!s.empty() && "".empty());
    assert!(s.starts("hell") && s.ends("rld") && s.has("o, w"));
    assert!(!s.starts("world") && !"a".ends("aa"));
    same!(s.find("o"), Some(4));
    same!(s.find(""), Some(0));
    same!(s.find("z"), None);
}

#[test]
fn parts() {
    let s = "key=value";

    same!(s.sub(0, 3), "key");
    same!(s.strip_start("key="), Some("value"));
    same!(s.strip_end("=value"), Some("key"));
    same!(s.strip_start("value"), None);
    same!(" \t a b \r\n".trim(), "a b");
    same!("  a ".trim_start(), "a ");
    same!("  a ".trim_end(), "  a");
    same!("   ".trim(), "");
}

#[test]
fn characters() {
    let s = "a\u{e9}\u{20ac}\u{1f600}";
    let want: [(usize, u32); 4] = [(0, 'a'), (1, 0xe9), (3, 0x20ac), (6, 0x1f600)];
    let mut n = 0;

    for (at, c) in s.indices() {
        assert!(at == want[n].0 && c == want[n].1);
        n += 1;
    }

    same!(n, 4);
    assert!(s.boundary(1) && !s.boundary(2) && s.boundary(10) && !s.boundary(11));
    same!(core::iter::count(s.chars()), 4);
}

#[test(panic)]
fn a_part_cannot_cut_a_character() {
    "\u{e9}".sub(0, 1);
}

#[test]
fn utf8_is_checked() {
    same!(utf8::check(&['o', 'k']), Some("ok"));

    let bad: [[u8; 4]; 7] = [
        [0x80, 0, 0, 0],
        [0xc0, 0xaf, 0, 0],
        [0xe0, 0x80, 0xaf, 0],
        [0xed, 0xa0, 0x80, 0],
        [0xf4, 0x90, 0x80, 0x80],
        [0xf8, 0x80, 0x80, 0x80],
        [0xe2, 0x82, 'a', 0],
    ];

    for x in &bad {
        same!(utf8::check(x), None);
    }

    same!(utf8::check(&[0xe2, 0x82]), None);
}

#[test]
fn every_character_goes_both_ways() {
    for c in 0u32..0x110000 {
        if c >= 0xd800 && c < 0xe000 {
            continue;
        }

        let mut to = [0u8; 4];
        let text = utf8::encode(c, &mut to);

        same!(utf8::decode(text.bytes(), 0), Some((c, text.len())));
    }
}

#[test]
fn bytes_of_ascii() {
    let (seven, a, z, under): (u8, u8, u8, u8) = ('7', 'a', 'Z', '_');

    assert!(seven.digit() && !a.digit());
    assert!(a.alpha() && z.upper() && a.lower() && !z.lower());
    assert!(under.ascii() && !under.alnum());
    assert!(z.lc() == 'z' && a.uc() == 'A' && seven.uc() == '7');
    same!(a.val(16), Some(10));
    same!(z.val(16), None);

    let spaces: [u8; 4] = [' ', '\t', '\n', '\r'];

    for x in &spaces {
        assert!(x.space());
    }

    assert!(!a.space());
}
