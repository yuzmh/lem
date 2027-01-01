# Arenas and allocators

Many values that end together, and where all memory of `alloc` comes from.

```rust
use alloc::Arena;

#[test]
fn copied() {
    let all = Arena::new();
    let part = all.copy(&[1, 2, 3]);
    let name = all.text("Ada");

    assert!(part.len() == 3 && name == "Ada");
}
```

## Arena

An `Arena` hands out memory by moving an address forward, and gives all of it back at once. It is
the cheapest way to make many small values, and they can point to one another.

```rust
use alloc::Arena;

struct Node {
    value: u32,
    next: Option<&Node>,
}

#[test]
fn chain() {
    let all = Arena::new();
    let mut first: Option<&Node> = None;

    for value in 0..100 {
        first = Some(all.put(Node { value, next: first }));
    }

    let mut sum = 0;

    while let Some(n) = first {
        sum += n.value;
        first = n.next;
    }

    same!(sum, 4950);
}
```

| Function          | What it does                            |
| ----------------- | --------------------------------------- |
| `Arena::new()`    | takes memory from the usual allocator   |
| `Arena::with(&a)` | takes it from the allocator `a`         |
| `put(x)`          | stores a value and returns `&mut` to it |
| `copy(&s)`        | stores a copy of a slice                |
| `text(s)`         | stores a text                           |
| `reset()`         | begins again with the same memory       |

What comes out borrows the arena, so it lives as long as any of them, and `reset` is an error while
something from it is still used. The values are **not dropped**: do not put a `Str` or a `Vec`
into an arena. `Arena::with` needs `#[unsafe(mem)]`, since the compiler does not check that `a`
lives as long.

## Your own allocator

All memory of `alloc` comes from one `static` with `#[global]`. With a library for C it is `Libc`,
which calls `malloc` through [`os`](os.md). A program can name its own, which replaces it
everywhere.

```rust
use alloc::{vec, Alloc, Libc};

struct Counting {
    inner: Libc,
    now: Atomic<usize>,
}

impl Alloc for Counting {
    fn alloc(&self, size: usize, align: usize) -> *mut u8 {
        self.now.add(size, SeqCst);
        self.inner.alloc(size, align)
    }

    fn free(&self, at: *mut u8, size: usize, align: usize) {
        self.now.sub(size, SeqCst);
        self.inner.free(at, size, align);
    }
}

#[global]
static COUNTING: Counting = Counting { inner: Libc {}, now: Atomic::new(0) };

#[test]
fn counted() {
    let v = vec!(1u32, 2, 3);

    same!(COUNTING.now.load(SeqCst), 12);
}
```

- `alloc(size, align)` returns null if there is no memory. `size` is never 0, and `align` is a power
  of two.
- `free(at, size, align)` gets the size and alignment from before, so it need not store them.
- `resize(at, old, new, align)` by default takes a new area and copies.
- Only the program chooses. A library with its own `#[global]` is an error.

## Bins: many small values

A program that takes and gives back many small values, such as a compiler, gets them faster from
`Bins`:

```melo
#[global]
static MEMORY: Bins = Bins {};
```

Each thread has a list of free blocks for each size up to 64 KiB, so nothing waits for a lock. A
thread keeps what it gives back for its own next values, and `malloc` has all larger blocks. The
memory of small blocks only goes back to the system when the program ends.

## Heap: without a library for C

In WebAssembly and on microcontrollers, memory comes from a `Heap`, a static region of the program:
1 MiB in WebAssembly, 1 KiB with addresses of 16 bits, 64 KiB elsewhere. A program that wants
another size names one:

```melo
#[global]
static MEMORY: Heap<4096> = Heap::new();
```

| Function      | What it does                     |
| ------------- | -------------------------------- |
| `Heap::new()` | a region of the size of its type |
| `left()`      | how much was never handed out    |

A `Heap` hands out blocks whose size is a power of two, from 16 bytes on, and keeps a list of free
ones for each size. It aligns to at most 4096. Free blocks are not joined, so ever larger requests
need room to spare. On a Cortex-M0, AVR and MSP430, which have no compare and swap, do not
allocate in an interrupt.

Next: [os](os.md).
