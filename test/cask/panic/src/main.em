// A function of its own for failed checks, which fails itself if `twice` is set.

#[panic]
fn stop(why: &str) {
    eprint!("mine: ", why);

    #[when(twice)]
    assert!(why.len() == 0, "again");
}

#[inline(never)]
fn at(all: &[u8], i: usize) -> u8 {
    assert!(i != 7, "seven is not good");
    all[i]
}

fn main() {
    print!("before");
    #[when(seven)]
    at(&[1, 2], 7);

    at(&[1, 2], 2);
}
