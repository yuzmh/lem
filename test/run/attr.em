// Attributes that change layouts, names and hints.

#[packed, derive(Copy)]
struct Tight {
    a: u8,
    b: u32,
    c: u16,
}

#[repr(c)]
struct Kept {
    a: u8,
    b: u32,
    c: u8,
}

struct Free {
    a: u8,
    b: u32,
    c: u8,
}

#[repr(u16)]
enum Wide {
    One,
    Two,
}

#[repr(c)]
enum Plain {
    One,
    Two,
}

#[align(64)]
struct Line {
    a: u8,
}

#[align(32)]
static TABLE: [u8; 4] = [1, 2, 3, 4];

#[test]
fn layouts() {
    assert!(__size::<Tight>() == 7 && __align::<Tight>() == 1);
    assert!(__size::<Kept>() == 12 && __size::<Free>() == 8);
    assert!(__size::<Wide>() == 2 && __size::<Plain>() == 4);
    assert!(__align::<Line>() == 64 && __size::<Line>() == 64);
    assert!(&TABLE as *const u8 as usize % 32 == 0);
}

#[test]
fn packed() {
    let mut all = [Tight { a: 1, b: 2, c: 3 }; 3];

    all[1].b += 70000;
    assert!(all[1].b == 70002 && all[2].c == 3 && all[1].c == 3 && all[2].a == 1);
}

fn sum(a: &[u32]) -> u32 {
    let mut n = 0u32;

    #[vectorize(8)]
    for x in a {
        n +%= *x;
    }

    #[unlikely]
    if n == 0 {
        return 1;
    }

    n
}

fn odd(n: u32) -> u32 {
    let mut i = 0;
    let mut all = 0;

    #[unroll(4)]
    while i < n {
        #[likely]
        if i % 2 == 1 && i > 0 {
            all += 1;
        }

        i += 1;
    }

    all
}

#[test]
fn hints() {
    assert!(sum(&[1, 2, 3]) == 6 && sum(&[]) == 1 && odd(9) == 4);
}

#[when(!apple)]
#[name("lem_other"), weak, section(".text.lem")]
fn named() -> u32 {
    7
}

#[when(apple)]
#[name("lem_other"), weak, section("__TEXT,__lem")]
fn named() -> u32 {
    7
}

extern "C" {
    #[name("getpid")]
    fn process() -> i32;
}

#[when(arch == "x86_64")]
#[target(avx2, fma)]
fn fast(a: u32) -> u32 {
    a + 1
}

#[test]
fn names() {
    assert!(
        named() == 7
            && #[unsafe(ffi)]
            process()
                > 0
    );

    #[when(arch == "x86_64" && has(avx2))]
    assert!(
        #[unsafe(asm)]
        fast(1)
            == 2
    );
}

#[test(panic)]
fn stops() {
    panic!();
}
