# Cookbook

Complete programs to copy and change. Each block compiles without the others.

## Count the words of the input

This program reads what is piped into it, and prints how often each word is there:

```rust
use alloc::{String, Vec};

extern "C" {
    fn read(file: i32, to: *mut u8, size: usize) -> isize;
}

struct Entry {
    word: String,
    count: u32,
}

fn count(all: &mut Vec<Entry>, word: &str) {
    for e in all.allmut() {
        if e.word.text() == word {
            e.count += 1;
            return;
        }
    }

    all.push(Entry {
        word: String::from(word),
        count: 1,
    });
}

fn input() -> Vec<u8> {
    let mut all = Vec::<u8>::new();
    let mut part = [0u8; 4096];

    loop {
        let n = #[unsafe(ffi)]
        read(0, &mut part as *mut u8, part.len());

        if n <= 0 {
            return all;
        }

        all.extend(&part[..n as usize]);
    }
}

fn main() -> i32 {
    let bytes = input();
    let mut all = Vec::<Entry>::new();

    match core::utf8::check(bytes.all()) {
        Some(text) => {
            for w in text.words() {
                count(&mut all, w);
            }
        },
        None => {
            eprintln!("this is no text");
            return 1;
        },
    }

    core::sort::sortby(all.allmut(), |a, b| a.count > b.count);

    for e in all.all() {
        println!(core::style::right(e.count, 6), " ", e.word.text());
    }

    0
}

#[test]
fn counts() {
    let mut all = Vec::<Entry>::new();

    for w in "a b a".words() {
        count(&mut all, w);
    }

    assert!(all.len() == 2 && all[0].count == 2);
}
```

## A stack on the heap

[`Vec`](alloc.md#lists) does this already. The example shows how a type owns memory:

```rust
use alloc::heap;

#[inv(self.len <= self.cap)]
struct Stack<T> {
    at: *mut T,
    len: usize,
    cap: usize,
}

impl Stack<T> {
    fn new(cap: usize) -> Self {
        Self {
            at: heap::get::<T>(cap),
            len: 0,
            cap,
        }
    }

    fn push(&mut self, x: T) -> bool {
        if self.len == self.cap {
            return false;
        }

        #[unsafe(mem)]
        self.at.at(self.len).write(x);
        self.len += 1;

        true
    }

    fn pop(&mut self) -> Option<T> {
        if self.len == 0 {
            return None;
        }

        self.len -= 1;
        Some(
            #[unsafe(mem)]
            self.at.at(self.len).read(),
        )
    }

    fn all(&self) -> &[T] {
        #[unsafe(mem)]
        slice_of(self.at, self.len)
    }
}

impl Drop for Stack<T> {
    fn drop(&mut self) {
        while let Some(x) = self.pop() {}

        #[unsafe(mem)]
        heap::give(self.at, self.cap);
    }
}

#[test]
fn stacks() {
    let words = [3u32, 1, 2];
    let mut s = Stack::<&u32>::new(2);

    assert!(s.push(&words[0]) && s.push(&words[1]) && !s.push(&words[2]));
    assert!(*s.all()[0] == 3);
    same!(s.pop(), Some(&1));
}
```

`drop` ends the elements first, because the compiler knows nothing about what lies behind a pointer.
The result of `all` borrows the stack, so nobody pushes while a slice of it is used.

## Search without a panic

The compiler proves that no index leaves the slice, and that nothing overflows:

```rust
#[no_panic]
fn find(a: &[u32], x: u32) -> Option<usize> {
    let mut low = 0usize;
    let mut high = a.len();

    while low < high && high <= a.len() {
        let middle = low + (high - low) / 2;

        if a[middle] == x {
            return Some(middle);
        }

        if a[middle] < x {
            low = middle + 1;
        } else {
            high = middle;
        }
    }

    None
}

#[test]
fn finds() {
    let a = [1u32, 3, 5, 7, 9];

    match find(&a, 7) {
        Some(i) => assert!(i == 3),
        None => panic!(),
    }

    if let Some(_) = find(&a, 4) {
        panic!();
    }
}
```

`high <= a.len()` is always true. It stands there because the compiler knows nothing about `high`
after the first turn.

## A queue in a ring

```rust
type Below<N: usize> = usize where self < N;

struct Ring<T, N: usize> {
    all: [T; N],
    from: Below<N>,
    len: usize,
}

impl Ring<T, N> {
    fn put(&mut self, x: T) -> bool {
        if self.len == N {
            return false;
        }

        self.all[(self.from + self.len) % N] = x;
        self.len += 1;

        true
    }

    fn take(&mut self) -> Option<&T> {
        if self.len == 0 {
            return None;
        }

        let at = self.from;

        self.from = (at + 1) % N;
        self.len -= 1;

        Some(&self.all[at])
    }
}

#[test]
fn turns() {
    let mut r = Ring::<u8, 3> {
        all: [0; 3],
        from: 0,
        len: 0,
    };
    let mut sum = 0u32;

    for i in 1u8..=5 {
        assert!(r.put(i));

        if let Some(x) = r.take() {
            sum += *x as u32;
        }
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

        for k in 0..8 {
            c = if c & 1 == 1 {
                0xedb88320 ^ (c >> 1)
            } else {
                c >> 1
            };
        }

        all[i] = c;
    }

    all
}

static TABLE: [u32; 256] = table();

#[no_panic]
fn crc32(bytes: &[u8]) -> u32 {
    let mut c = 0xffff_ffffu32;

    for b in bytes {
        c = TABLE[((c ^ *b as u32) & 255) as usize] ^ (c >> 8);
    }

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
            if i > from {
                yield &text[from..i];
            }

            from = i + 1;
        }
    }

    if from < text.len() {
        yield &text[from..];
    }
}

#[test]
fn splits() {
    let mut count = 0;
    let mut longest = 0;

    for w in words(&['a', ' ', ' ', 'b', 'c', 'd', ' ', 'e']) {
        count += 1;

        if w.len() > longest {
            longest = w.len();
        }
    }

    assert!(count == 3 && longest == 3);
}
```

## A product of matrices

```rust
struct Matrix<R: usize, C: usize> {
    at: [[f64; C]; R],
}

fn times<R: usize, K: usize, C: usize>(a: &Matrix<R, K>, b: &Matrix<K, C>) -> Matrix<R, C> {
    let mut y = Matrix::<R, C> { at: [[0.0; C]; R] };

    for i in 0..R {
        for k in 0..K {
            for j in 0..C {
                y.at[i][j] += a.at[i][k] * b.at[k][j];
            }
        }
    }

    y
}

#[test]
fn products() {
    let a = Matrix::<2, 2> {
        at: [[1.0, 2.0], [3.0, 4.0]],
    };
    let one = Matrix::<2, 2> {
        at: [[1.0, 0.0], [0.0, 1.0]],
    };

    assert!(times(&a, &one).at[1][0] == 3.0);
}
```

The order of the loops matters: `j` is the innermost one, so that both rows are read in order, and
LLVM can use vectors.

## Shapes of any kind

The types are only known at run time here:

```rust
trait Shape {
    fn area(&self) -> f64;
}

struct Circle {
    r: f64,
}

struct Rect {
    w: f64,
    h: f64,
}

impl Shape for Circle {
    fn area(&self) -> f64 {
        3.0 * self.r * self.r
    }
}

impl Shape for Rect {
    fn area(&self) -> f64 {
        self.w * self.h
    }
}

fn largest(all: &[&dyn Shape]) -> f64 {
    let mut most = 0.0;

    for s in all {
        let a = s.area();

        if a > most {
            most = a;
        }
    }

    most
}

#[test]
fn compares() {
    let (c, r) = (Circle { r: 2.0 }, Rect { w: 3.0, h: 5.0 });

    assert!(largest(&[&c, &r]) == 15.0);
}
```
