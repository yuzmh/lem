use core::{
    fmt::Buf,
    form::{bin, center, digits, hex, left, right},
};

#[test]
fn widths() {
    let mut to = Buf::<200>::new();

    write!(&mut to, "[", right(42, 5), "] [", left("é", 3), "] [", center(true, 7), "]");
    same!(to.text(), "[   42] [é  ] [ true  ]");
    to.clear();
    write!(&mut to, right("longer", 3), right(&[1, 2], 8));
    same!(to.text(), "longer  [1, 2]");
}

#[test]
fn bases() {
    let mut to = Buf::<300>::new();

    write!(&mut to, hex(255u8), " ", hex(-1i8), " ", hex(0), " ", bin(5u32), " ");
    write!(&mut to, digits(-255, 16, 4), " ", digits(7u8, 2, 5), " ", digits(35u64, 36, 0));
    same!(to.text(), "ff ff 0 101 -00ff 00111 z");
    to.clear();
    write!(&mut to, right(hex(0xabcu16), 6));
    same!(to.text(), "   abc");
}
