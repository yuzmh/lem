// Conditions that never hold, or that nothing proves.

type Percent = u8 where self <= 100;

#[inv(self.low <= self.high)]
struct Span {
    low: u32,
    high: u32,
}

#[pre(b != 0)]
fn div(a: u32, b: u32) -> u32 {
    a / b
}

fn always_out() -> u8 {
    let a = [1u8, 2, 3];
    a[3] //! this index is out of bounds
}

fn always_over() -> u8 {
    200u8 + 100 //! this overflows
}

fn always_zero(a: u32) -> u32 {
    a / 0 //! this divides by zero
}

fn zero_after(a: u32) -> u32 {
    a / 7 / (a % 0) //! this divides by zero
}

fn always_shift(a: u32) -> u32 {
    a << 32 //! this shifts by too many bits
}

fn too_large() {
    let p: Percent = 101; //! this value does not fit its type
}

fn breaks_pre() {
    div(1, 0); //! this call breaks a condition
}

fn breaks_inv() {
    Span { low: 2, high: 1 }; //! this breaks the invariant
}

fn lends_inv(s: &mut Span) {
    let r = &mut s.low; //! is part of an invariant
}

#[no_panic]
fn may_overflow(a: u32) -> u32 {
    a + 1 //! nothing proves that an overflow
}

#[no_panic]
fn may_leave(a: &[u8], i: usize) -> u8 {
    a[i] //! nothing proves that an index
}

#[no_panic]
fn good_index(a: &[u8], i: usize) -> u8 {
    if i < a.len() {
        a[i]
    } else {
        0
    }
}

#[no_panic]
fn good_middle(a: &[u8], low: usize, high: usize) -> u8 {
    if low < high && high <= a.len() {
        a[low + (high - low) / 2]
    } else {
        0
    }
}

#[no_panic]
fn good_sum(a: &[u32]) -> u64 {
    let mut n = 0u64;

    for x in a {
        n +%= *x as u64;
    }

    n
}

#[no_panic]
fn good_linear(x: u32, y: u32) -> u32 {
    if x < 100 && y < x * 2 {
        1000 / (x * 2 - y)
    } else {
        0
    }
}

#[no_panic] //! may end the program
fn calls_panic() {
    may_end(3);
}

#[inline(never)]
fn may_end(x: u32) {
    assert!(x == 3);
}

#[pure] //! may change memory of others
fn not_pure(x: &mut u32) {
    *x = 1;
}

#[inv(self.low <= self.high)]
struct Kept {
    low: u32,
    high: u32,
}

#[no_panic]
fn good_kept(s: &Kept) -> u32 {
    s.high - s.low
}

const OVER: u8 = add(200, 100);
const fn add(a: u8, b: u8) -> u8 {
    a + b //! this overflows while the program is compiled
}

const FIRST: u32 = SECOND; //! needs itself
const SECOND: u32 = FIRST;

#[no_panic]
fn total_from(a: &[u8], from: u64) -> u64 {
    let mut n = from;

    for c in a {
        n += *c as u64; //! nothing proves that an overflow
    }

    n
}

fn why(text: &str) {
    panic!(text); //! this has to be a text
}

// An invariant can also read its fields in a function.
#[inv(self.isfine())]
struct Called {
    low: u32,
    high: u32,
}

impl Called {
    const fn isfine(&self) -> bool {
        self.low <= self.high
    }
}

fn lends_called(k: &mut Called) {
    let r = &mut k.low; //! is part of an invariant
}
