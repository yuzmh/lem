# Count the words

This program reads what is piped into it, and prints how often each word appears, the most frequent
first. It shows how to read input, which `std` does not do yet.

## 1. Count into a map

A [`Map`](../cask/maps.md) has a number for each word. A `Str` owns its text, so a `Str` is made
only for a new word; `get_mut` finds an old one by the `&str` that `words` gives.

```melo
fn count(all: &mut Map<Str, u32>, text: &str) {
    for w in text.words() {
        if let Some(n) = all.get_mut(w) {
            *n += 1;
            continue;
        }

        all.put(Str::from(w), 1);
    }
}
```

## 2. Read the input

`read` is a function of C that fills a buffer and returns how many bytes it put there, or 0 at the
end. Calling it needs `#[unsafe(ffi)]`; see [Calling C](../tour/ffi.md).

```melo
extern "C" {
    fn read(file: i32, to: *mut u8, size: usize) -> isize;
}
```

The loop collects parts of 4096 bytes into a `Vec`, until `read` gives 0 or less.

## 3. Check that it is a text

Bytes from outside may not be UTF-8, so `core::utf8::check` returns `None` then.

## 4. Sort by the count

A map has no order. The program moves its pairs into a `Vec` of `(count, word)` and sorts with its
own test for "comes before": the larger count first.

## The whole program

```rust
use alloc::{Map, Str, Vec};

extern "C" {
    fn read(file: i32, to: *mut u8, size: usize) -> isize;
}

fn count(all: &mut Map<Str, u32>, text: &str) {
    for w in text.words() {
        if let Some(n) = all.get_mut(w) {
            *n += 1;
            continue;
        }

        all.put(Str::from(w), 1);
    }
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
    let mut all = Map::<Str, u32>::new();

    match core::utf8::check(&bytes) {
        Some(text) => count(&mut all, text),
        None => {
            eprintln!("this is no text");
            return 1;
        },
    }

    let mut sorted = Vec::<(u32, &str)>::new();

    for (word, n) in all.iter() {
        sorted.push((*n, word));
    }

    sorted.sort_by(|a, b| a.0 > b.0);

    for e in &sorted {
        println!(e.0, " ", e.1);
    }

    0
}

#[test]
fn counts() {
    let mut all = Map::<Str, u32>::new();

    count(&mut all, "a b a");
    assert!(all.len() == 2 && all.get("a") == Some(&2));
}
```

`main` returns an `i32`, which is the status of the program. `sorted` holds `&str` that borrow from
the map, so the map lives as long as the list.

```sh
melo run words.me < notes.txt
```
