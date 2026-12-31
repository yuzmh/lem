// Branches, loops, patterns and names.

fn fib(n: u32) -> u64 {
    if n < 2 {
        n as u64
    } else {
        fib(n - 1) + fib(n - 2)
    }
}

fn classify(n: i32) -> i32 {
    match n {
        0 => 100,
        1 | 2 | 3 => 200,
        10..20 => 300,
        x if x < 0 => -x,
        _ => 400,
    }
}

#[test]
fn matching() {
    assert!(classify(0) == 100);
    assert!(classify(3) == 200);
    assert!(classify(19) == 300);
    assert!(classify(20) == 400);
    assert!(classify(-7) == 7);
}

#[test]
fn loops() {
    let mut n = 0;

    for i in 0..10 {
        if i == 3 {
            continue;
        }
        if i == 7 {
            break;
        }
        n += i;
    }

    assert!(n == 18);

    let mut last = 0u8;

    for i in 250u8..=255 {
        last = i;
    }

    assert!(last == 255);

    let mut k = 0;
    let found = loop {
        k += 1;

        if k * k > 50 {
            break k;
        }
    };

    assert!(found == 8);

    let mut x = 100;

    while x > 1 {
        x = x / 3;
    }

    assert!(x == 1);
    assert!(fib(15) == 610);
}

#[test]
fn arrays() {
    let mut a = [0u32; 8];

    for i in 0..8 {
        a[i] = (i * i) as u32;
    }

    let mut total = 0;

    for x in &a {
        total += *x;
    }

    assert!(total == 140);

    for x in &mut a {
        *x += 1;
    }

    assert!(a[7] == 50);

    let part = &a[2..5];

    assert!(part.len() == 3 && part[0] == 5);

    let b = [[1, 2, 3], [4, 5, 6]];

    assert!(b[1][2] == 6 && b.len() == 2);
}

#[test]
fn shadow() {
    let x = 1;
    let x = x + 1;

    {
        let x = x * 10;

        assert!(x == 20);
    }

    assert!(x == 2);

    let y;

    if x == 2 {
        y = 5;
    } else {
        y = 6;
    }

    assert!(y == 5);
}

#[test]
fn texts() {
    let s = "h\u{e9}\n";

    assert!(s.len() == 4);
    assert!(
        #[unsafe(mem)]
        *(s as *const u8)
            == 'h' as u8
    );
}

#[test(panic)]
fn bounds() {
    let a = [1, 2, 3];
    let i = some(3) as usize;

    assert!(a[i] == 0);
}

#[test(panic)]
fn stop() {
    panic!();
}

#[inline(never)]
fn some(n: u8) -> u8 {
    n
}

#[test]
fn parts_of_slices() {
    let mut a = [1, 2, 3, 4, 5];

    assert!(a[..2] == [1, 2] && a[3..] == [4, 5] && a[..].len() == 5);
    assert!(a[1..][..2] == [2, 3] && a[5..].len() == 0);

    let last = &mut a[4..];

    last[0] = 9;
    assert!(a[4] == 9);
}

#[test(panic)]
fn a_part_behind_the_end() {
    let a = [1, 2, 3];
    let n = some(4) as usize;

    &a[n..];
}
