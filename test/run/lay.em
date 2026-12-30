// Layouts: no field and no tag takes more than it needs.
type Percent = u8 where self <= 100;
type Late = i32 where self >= 10;

#[derive(Copy, Equal)]
enum Color {
    Red,
    Green,
    Blue,
}

struct Wide {
    a: u64,
    b: u8,
}

struct Link {
    value: u32,
    next: Option<&Link>,
}

#[derive(Equal, Debug)]
enum Many {
    One,
    Two(u64, u8),
    Three(u32),
    Four,
}

enum Odd {
    Zero,
    One,
    Text(&str),
    Last(u16),
}

enum Deep {
    In(Option<Option<bool>>),
    Out,
    Far,
}

enum Pair {
    Left(u8, bool),
    Right(u16),
}

fn id<T>(x: T) -> T {
    x
}

fn isnone<T>(x: &Option<T>) -> bool {
    match x {
        None => true,
        Some(_) => false,
    }
}

#[when(word == "32")]
#[test]
fn small() {
    assert!(size_of::<Option<&u32>>() == 4 && size_of::<Option<&str>>() == 8);
    assert!(size_of::<Option<fn(u8)>>() == 4 && size_of::<Link>() == 8);
}

#[when(word == "64")]
#[test]
fn sizes() {
    assert!(size_of::<Option<&u32>>() == 8 && size_of::<Option<&str>>() == 16);
    assert!(size_of::<Option<bool>>() == 1 && size_of::<Option<Color>>() == 1);
    assert!(size_of::<Option<Option<bool>>>() == 1 && size_of::<Deep>() == 1);
    assert!(size_of::<Option<Percent>>() == 1 && size_of::<Option<Late>>() == 4);
    assert!(size_of::<Option<fn(u8)>>() == 8 && size_of::<Option<u32>>() == 8);
    assert!(size_of::<Many>() == 16 && size_of::<Option<Many>>() == 16);
    assert!(size_of::<Link>() == 16 && size_of::<Odd>() == 16);
    assert!(size_of::<Option<(u32, bool)>>() == 8);
    assert!(size_of::<Option<Wide>>() == 24);
}

#[test]
fn nested() {
    let all: [Option<Option<bool>>; 4] = [None, Some(None), Some(Some(false)), Some(Some(true))];
    let mut sum = 0;

    for x in &all {
        sum = sum * 10
            + match id(x) {
                None => 1,
                Some(None) => 2,
                Some(Some(false)) => 3,
                Some(Some(true)) => 4,
            };
    }

    assert!(sum == 1234);
}

fn number(o: &Odd) -> usize {
    match o {
        Odd::Zero => 100,
        Odd::One => 200,
        Odd::Text(t) => t.len(),
        Odd::Last(n) => *n as usize,
    }
}

#[test]
fn others() {
    let mut o = Odd::Text("abc");
    assert!(number(&o) == 3);
    o = Odd::Last(77);
    assert!(number(&o) == 77);
    o = Odd::Zero;
    assert!(number(&o) == 100);
    o = Odd::One;
    assert!(number(&o) == 200 && number(&Odd::Text("")) == 0);
}

#[test]
fn bounds() {
    let low: Option<Percent> = Some(0);
    let high: Option<Percent> = Some(100);
    let none: Option<Percent> = None;
    let late: Option<Late> = Some(10);
    let never: Option<Late> = None;

    assert!(low == Some(0) && high == Some(100) && none == None);
    assert!(late == Some(10) && never == None);
}

#[test]
fn links() {
    let c = Link {
        value: 3,
        next: None,
    };
    let b = Link {
        value: 2,
        next: Some(&c),
    };
    let a = Link {
        value: 1,
        next: Some(&b),
    };
    let mut at = Some(&a);
    let mut sum = 0;

    while let Some(x) = at {
        sum = sum * 10 + x.value;
        at = x.next;
    }

    assert!(sum == 123);
}

#[test]
fn many() {
    let mut all = [Many::One, Many::Two(1, 2), Many::Three(3), Many::Four];

    if let Many::Two(a, b) = &mut all[1] {
        *a = 0xffffffffffffffff;
        *b = 255;
    }

    assert!(all[0] == Many::One && all[1] == Many::Two(0xffffffffffffffff, 255));
    assert!(all[2] == Many::Three(3) && all[3] == Many::Four);
}

const EMPTY: Option<&[u8]> = Some(&[]);
const NOTHING: Option<&str> = None;
static ALL: [Option<&str>; 3] = [Some(""), None, Some("x")];

fn twice(x: u32) -> u32 {
    x * 2
}

static CALL: [Option<fn(u32) -> u32>; 2] = [None, Some(twice)];

#[test]
fn constants() {
    assert!(!isnone(&EMPTY) && isnone(&NOTHING));
    assert!(ALL[0] == Some("") && ALL[1] == None && ALL[2] == Some("x"));
    assert!(isnone(&CALL[0]));
    if let Some(f) = CALL[1] {
        assert!(f(4) == 8);
    } else {
        panic!();
    }
}

struct Own {
    id: &atomic<u32>,
}

impl Drop for Own {
    fn drop(&mut self) {
        self.id.add(1, relaxed);
    }
}

#[test]
fn drops() {
    let n = atomic::new(0u32);
    let mut x = Some(Own { id: &n });

    x = None;
    assert!(n.load(relaxed) == 1);
    x = Some(Own { id: &n });
    {
        let y = x;
        if let Some(z) = y {
            assert!(z.id.load(relaxed) == 1);
        }
    }
    assert!(n.load(relaxed) == 2);
}

#[test]
fn pairs() {
    assert!(size_of::<Pair>() == 4);
    let all = [Pair::Left(9, true), Pair::Right(500)];
    let mut sum = 0u32;

    for x in &all {
        sum += match x {
            Pair::Left(a, b) => *a as u32 + *b as u32,
            Pair::Right(c) => *c as u32,
        };
    }

    assert!(sum == 510);
}

fn length(x: &str) -> usize {
    x.len()
}

#[test]
fn through() {
    let a = "abc";
    let b = &a;

    assert!(length(b) == 3 && length(&b) == 3 && Some("x") == Some("x"));
    assert!(Some(&5u32) == Some(&5) && Some(&5u32) != None);
}
