// Code that depends on what it is built for.

#[when(os == "linux" && !(arch == "other"))]
fn which() -> u32 {
    1
}

#[when(os != "linux")]
fn which() -> u32 {
    2
}

struct Pair {
    a: u32,
    #[when(missing)]
    b: Nothing,
    #[when(test)]
    c: u32,
}

enum Kind {
    One,
    #[when(missing)]
    Two,
}

#[test]
fn whens() {
    let x = Pair {
        a: 1,
        #[when(missing)]
        b: 0,
        c: 2,
    };
    let mut n = which();

    #[when(missing)]
    n = 100;

    #[when(test)]
    {
        n += 10;
    }

    assert!(n == which() + 10 && n == if when!(os == "linux") { 11 } else { 12 });
    assert!(x.a + x.c == 3);
    assert!(when!(test) && !when!(missing || os == "none"));

    let k = match Kind::One {
        #[when(missing)]
        Kind::Two => 5,
        Kind::One => 7,
    };

    assert!(k == 7);
}
