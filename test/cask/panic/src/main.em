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

trait Less {
    fn less(&self, n: u32) -> u32;
}

struct Three {}

impl Less for Three {
    #[pre(n >= 3)]
    fn less(&self, n: u32) -> u32 {
        n - 3
    }
}

#[inline(never)]
fn through(l: &dyn Less, n: u32) -> u32 {
    l.less(n)
}

fn main() {
    print!("before");
    #[when(object)]
    print!(through(&Three {}, 1));

    #[when(seven)]
    at(&[1, 2], 7);

    at(&[1, 2], 2);
}
