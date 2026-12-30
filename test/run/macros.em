// Macros for expressions and for items.

macro square(x: Expr) -> Expr {
    quote {
        {
            let v = $x;
            v * v
        }
    }
}

macro unless(cond: Expr, value: Expr, other: Expr) -> Expr {
    quote { if $cond { $other } else { $value } }
}

macro power4(x: Expr) -> Expr {
    let two = quote { square!($x) };

    quote { square!($two) }
}

macro repeat3(x: Expr) -> Expr {
    let mut all = quote { 0 };

    for i in 0..3 {
        all = quote { $all + $x };
    }

    all
}

#[test]
fn macros() {
    let v = 5;

    assert!(square!(10 + 2) == 144);
    assert!(square!(v + 1) == 36);
    assert!(power4!(2) == 16);
    assert!(unless!(v == 5, 1, 2) == 2);
    assert!(repeat3!(v) == 15);
}

struct Counter {
    n: usize,
}

macro getter(name: Expr, of: Type, value: Expr) -> Items {
    quote { impl Counter { fn $name(&self) -> $of { let n = self.n; $value + n as $of } } }
}

getter!(first, u32, 1);
getter!(second, u64, 2);

macro table(name: Expr, all: [Expr]) -> Items {
    let mut list = quote {};

    for i in 0..all.len() {
        list = list + all[i];
    }

    quote {
        const $name: [u32; ${number(all.len())}] = [$list];

        fn total() -> u32 { let mut n = 0; for x in &$name { n += *x; } n }
    }
}

table!(TABLE, 1, 2, 3);

macro twice(item: Item) -> Items {
    let name = ident(item.name());

    quote { $item fn again(x: u32) -> u32 { $name($name(x)) } }
}

#[twice]
fn next(x: u32) -> u32 {
    x + 1
}

macro kind(t: Type) -> Expr {
    quote { size_of::<$t>() }
}

macro choose(x: Expr, arms: [Expr]) -> Expr {
    let mut all = quote {};

    for i in 0..arms.len() / 2 {
        let from = arms[2 * i];
        let to = arms[2 * i + 1];

        all = all + quote { $from => $to };
    }

    quote { match $x { $all, _ => 0 } }
}

#[test]
fn made() {
    let t = Counter { n: 1 };

    assert!(t.first() == 2 && t.second() == 3);
    assert!(TABLE[2] == 3 && total() == 6 && again(1) == 3);

    let word = size_of::<usize>();

    assert!(kind!([u16; 4]) == 8 && kind!(&[u8]) == 2 * word && kind!(*mut u8) == word);
    assert!(kind!(Option<u32>) == 8 && kind!((u8, [u8; 2])) == 3);
    assert!(kind!(fn(u8) -> u8) == word);
    assert!(choose!(3, 1, 10, 3, 30) == 30 && choose!(4, 1, 10) == 0);
}
