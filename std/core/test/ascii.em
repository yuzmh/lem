fn byte(c: u8) -> u8 {
    c
}

#[test]
fn kinds_of_bytes() {
    assert!(byte('7').isdigit());
    assert!(byte('F').ishexdigit());
    assert!(!byte('g').ishexdigit());
    assert!(byte('a').islower());
    assert!(byte('A').isupper());
    assert!(byte('z').isalphabetic());
    assert!(byte('9').isalphanumeric());
    assert!(byte('!').ispunctuation());
    assert!(byte(' ').iswhitespace());
    assert!(!byte(' ').isgraphic());
    assert!(byte('\n').iscontrol());
    assert!(byte(200).isascii() == false);
}

#[test]
fn changing_case() {
    same!(byte('a').toupper(), byte('A'));
    same!(byte('A').tolower(), byte('a'));
    same!(byte('1').toupper(), byte('1'));
}

#[test]
fn values_of_digits() {
    same!(byte('7').todigit(10), Some(7));
    same!(byte('z').todigit(36), Some(35));
    same!(byte('a').todigit(10), None);
    same!(byte(' ').todigit(36), None);
}
