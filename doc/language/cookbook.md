# Cookbook

Complete programs to copy and change. Each block compiles without the others.

## Print a number

There is no function that prints, so this one writes digits to a buffer, and the buffer to the
terminal:

```rust
extern "C" {
    fn write(file: i32, bytes: *const u8, size: usize) -> isize;
}

fn print(bytes: &[u8]) {
    #[unsafe(ffi)] write(1, bytes as *const u8, bytes.len());
}

// Writes `n` to the end of `to`, and returns where it begins.
fn digits(to: &mut [u8; 20], n: u64) -> usize {
    let mut at = to.len();
    let mut left = n;

    loop {
        at -= 1;
        to[at] = '0' + (left % 10) as u8;
        left /= 10;

        if left == 0 { return at; }
    }
}

fn main() {
    let mut text = [0u8; 20];
    let from = digits(&mut text, 1234567890);

    print(&text[from..20]);
    print(&['\n']);
}

#[test]
fn prints() {
    let mut text = [0u8; 20];
    let from = digits(&mut text, 405);

    assert!(from == 17 && text[17] == '4' && text[19] == '5');
}
```

## A list that grows

```rust
extern "C" {
    fn malloc(size: usize) -> *mut u8;
    fn free(at: *mut u8);
}

#[inv(self.len <= self.cap)]
struct Vec<T> { at: *mut T, len: usize, cap: usize }

impl Vec<T> {
    fn new() -> Self { Self { at: 0usize as *mut T, len: 0, cap: 0 } }

    fn push(&mut self, x: T) {
        if self.len == self.cap { self.grow(); }

        #[unsafe(mem)] self.at.at(self.len).write(x);
        self.len += 1;
    }

    fn pop(&mut self) -> Option<T> {
        if self.len == 0 { return None; }

        self.len -= 1;
        Some(#[unsafe(mem)] self.at.at(self.len).read())
    }

    fn all(&self) -> &[T] { #[unsafe(mem)] slice_of(self.at as *const T, self.len) }

    fn allmut(&mut self) -> &mut [T] { #[unsafe(mem)] slice_mut(self.at, self.len) }

    #[cold]
    fn grow(&mut self) {
        let cap = if self.cap == 0 { 4 } else { self.cap * 2 };
        let to = #[unsafe(ffi)] malloc(cap * size_of::<T>()) as *mut T;

        assert!(to as usize != 0);

        for i in 0..self.len {
            #[unsafe(mem)] to.at(i).write(self.at.at(i).read());
        }

        #[unsafe(ffi)] free(self.at as *mut u8);
        self.cap = cap;
        self.at = to;
    }
}

impl Drop for Vec<T> {
    fn drop(&mut self) {
        while let Some(x) = self.pop() {}

        #[unsafe(ffi)] free(self.at as *mut u8);
    }
}

#[test]
fn numbers() {
    let mut v: Vec<u64> = Vec::new();

    for i in 0u64..1000 { v.push(i * i); }

    let mut sum = 0;

    for x in v.all() { sum += *x; }

    v.allmut()[0] = 5;

    assert!(sum == 332833500 && v.all()[0] == 5);
}

#[test]
fn references() {
    let words = [3u32, 1, 2];
    let mut v: Vec<&u32> = Vec::new();

    for w in &words {
        if *w > 1 { v.push(w); }
    }

    assert!(v.all().len() == 2 && *v.all()[1] == 2);
}
```

`drop` ends the elements first, because the compiler knows nothing about what lies behind a pointer.
The second test has [references in the list](ownership.md#references-in-containers): `v` borrows
`words` from the first `push` on.

## An arena

An arena hands out parts of one block of memory, and ends all of them at once. This is faster than
`malloc` for many small values:

```rust
#[inv(self.used <= N)]
struct Arena<N: usize> { bytes: [u8; N], used: usize }

impl Arena<N> {
    fn new() -> Self { Self { bytes: [0; N], used: 0 } }

    // The next `size` bytes, or None if there is no room.
    fn take(&mut self, size: usize) -> Option<&mut [u8]> {
        let from = self.used;

        if size > N - from { return None; }

        self.used += size;
        Some(&mut self.bytes[from..from + size])
    }

    fn clear(&mut self) { self.used = 0; }
}

#[test]
fn takes() {
    let mut a = Arena::<64>::new();

    if let Some(part) = a.take(40) { part[39] = 1; } else { panic!(); }
    if let Some(_) = a.take(30) { panic!(); }

    a.clear();

    if let Some(part) = a.take(64) { assert!(part[39] == 1); } else { panic!(); }
}
```

The compiler sees that a part borrows the arena. So nobody uses one after `clear`, and only one part
can be used at a time.

## Search without a panic

The compiler proves that no index leaves the slice, and that nothing overflows:

```rust
#[no_panic]
fn find(a: &[u32], x: u32) -> Option<usize> {
    let mut low = 0usize;
    let mut high = a.len();

    while low < high && high <= a.len() {
        let middle = low + (high - low) / 2;

        if a[middle] == x { return Some(middle); }

        if a[middle] < x { low = middle + 1; } else { high = middle; }
    }

    None
}

#[test]
fn finds() {
    let a = [1u32, 3, 5, 7, 9];

    match find(&a, 7) { Some(i) => assert!(i == 3), None => panic!() }

    if let Some(_) = find(&a, 4) { panic!(); }
}
```

`high <= a.len()` is always true. It stands there because the compiler knows nothing about `high`
after the first turn.

## A queue in a ring

```rust
type Below<N: usize> = usize where self < N;

struct Ring<T, N: usize> { all: [T; N], from: Below<N>, len: usize }

impl Ring<T, N> {
    fn put(&mut self, x: T) -> bool {
        if self.len == N { return false; }

        self.all[(self.from + self.len) % N] = x;
        self.len += 1;

        true
    }

    fn take(&mut self) -> Option<&T> {
        if self.len == 0 { return None; }

        let at = self.from;

        self.from = (at + 1) % N;
        self.len -= 1;

        Some(&self.all[at])
    }
}

#[test]
fn turns() {
    let mut r = Ring::<u8, 3> { all: [0; 3], from: 0, len: 0 };
    let mut sum = 0u32;

    for i in 1u8..=5 {
        assert!(r.put(i));

        if let Some(x) = r.take() { sum += *x as u32; }
    }

    assert!(sum == 15 && r.put(1) && r.put(2) && r.put(3) && !r.put(4));
}
```

## A checksum from a table

The table is computed once, by the compiler:

```rust
const fn table() -> [u32; 256] {
    let mut all = [0u32; 256];

    for i in 0..256 {
        let mut c = i as u32;

        for k in 0..8 { c = if c & 1 == 1 { 0xedb88320 ^ (c >> 1) } else { c >> 1 }; }

        all[i] = c;
    }

    all
}

static TABLE: [u32; 256] = table();

#[no_panic]
fn crc32(bytes: &[u8]) -> u32 {
    let mut c = 0xffff_ffffu32;

    for b in bytes { c = TABLE[((c ^ *b as u32) & 255) as usize] ^ (c >> 8); }

    !c
}

#[test]
fn checks() {
    assert!(crc32(&['1', '2', '3', '4', '5', '6', '7', '8', '9']) == 0xcbf43926);
}
```

## Words of a text

A generator gives one word after another, as parts of the text:

```rust
fn words(text: &[u8]) -> gen<&[u8]> {
    let mut from = 0;

    for i in 0..text.len() {
        if text[i] == ' ' {
            if i > from { yield &text[from..i]; }

            from = i + 1;
        }
    }

    if from < text.len() { yield &text[from..text.len()]; }
}

#[test]
fn splits() {
    let mut count = 0;
    let mut longest = 0;

    for w in words(&['a', ' ', ' ', 'b', 'c', 'd', ' ', 'e']) {
        count += 1;

        if w.len() > longest { longest = w.len(); }
    }

    assert!(count == 3 && longest == 3);
}
```

## A product of matrices

```rust
struct Matrix<R: usize, C: usize> { at: [[f64; C]; R] }

fn times<R: usize, K: usize, C: usize>(a: &Matrix<R, K>, b: &Matrix<K, C>) -> Matrix<R, C> {
    let mut y = Matrix::<R, C> { at: [[0.0; C]; R] };

    for i in 0..R {
        for k in 0..K {
            for j in 0..C { y.at[i][j] += a.at[i][k] * b.at[k][j]; }
        }
    }

    y
}

#[test]
fn products() {
    let a = Matrix::<2, 2> { at: [[1.0, 2.0], [3.0, 4.0]] };
    let one = Matrix::<2, 2> { at: [[1.0, 0.0], [0.0, 1.0]] };

    assert!(times(&a, &one).at[1][0] == 3.0);
}
```

The order of the loops matters: `j` is the innermost one, so that both rows are read in order, and
LLVM can use vectors.

## Shapes of any kind

The types are only known at run time here:

```rust
trait Shape { fn area(&self) -> f64; }

struct Circle { r: f64 }
struct Rect { w: f64, h: f64 }

impl Shape for Circle { fn area(&self) -> f64 { 3.0 * self.r * self.r } }
impl Shape for Rect { fn area(&self) -> f64 { self.w * self.h } }

fn largest(all: &[&dyn Shape]) -> f64 {
    let mut most = 0.0;

    for s in all {
        let a = s.area();

        if a > most { most = a; }
    }

    most
}

#[test]
fn compares() {
    let (c, r) = (Circle { r: 2.0 }, Rect { w: 3.0, h: 5.0 });

    assert!(largest(&[&c, &r]) == 15.0);
}
```
