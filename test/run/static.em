// Statics, also large ones that a program only fills when it starts.

static NUMBERS: [u32; 4000] = [7; 4000];
static ZEROS: [u64; 4000] = [0; 4000];
static BYTES: [u8; 5000] = [0xab; 5000];
static TEXTS: [&str; 3] = ["one", "", "three"];

fn sum(all: &[u32]) -> u32 {
    let mut sum = 0u32;

    for x in all {
        sum += *x;
    }

    sum
}

#[test]
fn repeated() {
    assert!(sum(&NUMBERS) == 28000);
    assert!(BYTES[4999] == 0xab);
}

#[test]
fn empty() {
    assert!(ZEROS[3999] == 0);
}

#[test]
fn texts() {
    assert!(TEXTS[0].len() == 3);
    assert!(TEXTS[1].len() == 0);
    assert!(TEXTS[2].len() == 5);
}
