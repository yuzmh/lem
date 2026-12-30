#[test]
fn decoding_each_size() {
    same!(utf8::decode(&[0x41], 0), Some((0x41, 1)));
    same!(utf8::decode("é".bytes(), 0), Some((0xe9, 2)));
    same!(utf8::decode("€".bytes(), 0), Some((0x20ac, 3)));
    same!(utf8::decode("😀".bytes(), 0), Some((0x1f600, 4)));
}

#[test]
fn bytes_that_are_no_utf8() {
    // A part alone, a longer form than needed, a surrogate, too large, and cut off.
    assert!(utf8::check(&[0x80u8]).isnone());
    assert!(utf8::check(&[0xc0u8, 0x80]).isnone());
    assert!(utf8::check(&[0xe0u8, 0x80, 0x80]).isnone());
    assert!(utf8::check(&[0xedu8, 0xa0, 0x80]).isnone());
    assert!(utf8::check(&[0xf4u8, 0x90, 0x80, 0x80]).isnone());
    assert!(utf8::check(&[0xf8u8, 0x80, 0x80, 0x80]).isnone());
    assert!(utf8::check(&[0xe2u8, 0x82]).isnone());
    assert!(utf8::check(&[0x41u8, 0xc3, 0x41]).isnone());
}

#[test]
fn every_character_comes_back_from_its_bytes() {
    let mut c = 0u32;

    while c <= 0x10ffff {
        if c < 0xd800 || c >= 0xe000 {
            let mut to = [0u8; 4];
            let text = utf8::encode(c, &mut to);
            let size = text.len();

            same!(utf8::decode(text.bytes(), 0), Some((c, size)));
        }

        c += 37;
    }
}

#[test]
fn characters_and_where_they_are() {
    let mut all = 0usize;
    let mut sum = 0u32;

    for (at, c) in "aé€".charindices() {
        all = all * 10 + at;
        sum += c;
    }

    same!(all, 13);
    same!(sum, 0x61 + 0xe9 + 0x20ac);
    same!(iter::count("aé€".chars()), 3);
}

#[test]
fn parts_of_a_text() {
    same!("hello".sub(1, 4), "ell");
    same!("é!".sub(0, 2), "é");
    assert!("é".isboundary(0));
    assert!(!"é".isboundary(1));
    assert!("é".isboundary(2));
    assert!(!"é".isboundary(3));
}

#[test(panic)]
fn a_part_cannot_cut_a_character() {
    "é".sub(0, 1);
}

#[test]
fn finding_texts() {
    same!("banana".find("an"), Some(1));
    same!("banana".rfind("an"), Some(3));
    same!("banana".find("x"), None);
    same!("ab".find("abc"), None);
    same!("ab".rfind("abc"), None);
    same!("ab".find(""), Some(0));
    same!("ab".rfind(""), Some(2));
    assert!("banana".contains("nan"));
}

#[test]
fn beginnings_and_ends() {
    assert!("banana".startswith("ban"));
    assert!("banana".endswith("ana"));
    same!("banana".stripprefix("ban"), Some("ana"));
    same!("banana".stripsuffix("na"), Some("bana"));
    same!("banana".stripprefix("x"), None);
    same!("key=value".splitonce("="), Some(("key", "value")));
    same!("key".splitonce("="), None);
}

// The parts joined with `|`, so that a test can name them all.
fn joined<G>(parts: G) -> fmt::Buffer<64> {
    let mut to = fmt::Buffer::<64>::new();

    for x in parts {
        write!(&mut to, x, "|");
    }

    to
}

#[test]
fn splitting() {
    same!(joined("a,b,,c".split(",")).text(), "a|b||c|");
    same!(joined(",".split(",")).text(), "||");
    same!(joined("".split(",")).text(), "|");
    same!(joined("a::b".split("::")).text(), "a|b|");
}

#[test]
fn lines_and_words() {
    same!(
        joined("one\ntwo\r\n\nthree\n".lines()).text(),
        "one|two||three|"
    );
    same!(joined("".lines()).text(), "");
    same!(joined("  a \t b\n".words()).text(), "a|b|");
    same!(joined("   ".words()).text(), "");
}

#[test]
fn trimming() {
    same!("  a b\n".trim(), "a b");
    same!("  a".trimstart(), "a");
    same!("a  ".trimend(), "a");
    same!(" \t ".trim(), "");
}

#[test]
fn comparing_without_case() {
    assert!("Hello".equalfold("hELLO"));
    assert!(!"Hello".equalfold("Hell"));
    assert!("".isempty());
}
