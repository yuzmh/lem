# Box, Rc and allocators

On this page: one value on the heap, shared ownership, and where memory comes from.

## Box

A `Box<T>` owns one value on the heap. A type can contain itself only behind a pointer such as this,
since it would have no end of size.

```rust
use alloc::Box;

enum Tree {
    Leaf(u32),
    Node(Box<Tree>, Box<Tree>),
}

impl Tree {
    fn sum(&self) -> u32 {
        match self {
            Leaf(n) => *n,
            Node(a, b) => a.sum() + b.sum(),
        }
    }
}

#[test]
fn trees() {
    let t = Tree::Node(Box::new(Tree::Leaf(1)), Box::new(Tree::Leaf(2)));

    same!(t.sum(), 3);
}
```

`*b` is the value and `b.into()` takes it out. A box stands for its value, so fields and methods
are there. `b.leak()` gives the address and no longer ends the value, and `Box::own(at)`, which
needs `#[unsafe(mem)]`, makes a box of it again. `Box<dyn Trait>` is on the page of
[objects](../tour/objects.md).

## Rc

An `Rc<T>` lets several owners share one value. `clone()` makes another owner, and the value ends
with the last one. Nobody can change it while there are others.

```rust
use alloc::Rc;

#[test]
fn shared() {
    let mut a = Rc::new(5u32);
    let b = a.clone();

    assert!(*b == 5 && a.owners() == 2 && a.same(&b));
    assert!(a.get_mut().none());
}
```

Two values that own each other in a circle never end. Use an [arena](arena.md) for such a graph.
An `Rc` belongs to one thread.

## Your own allocator

All memory of `alloc` comes from one `static` with `#[global]`. With a library for C, it is `Libc`,
which calls `malloc`. A program can name its own, which replaces it everywhere.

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

- `alloc` returns null if there is no memory. `size` is never 0, and `align` is a power of two.
- `free` gets the size and alignment from before, so an allocator need not store them.
- The trait also has `resize`, which by default takes a new area and copies.
- Only the program chooses. A library with its own `#[global]` is an error.

## Without a library for C

In WebAssembly and on microcontrollers, memory comes from a `Heap`, a static region of the program:
1 MiB in WebAssembly, 1 KiB with addresses of 16 bits, 64 KiB elsewhere. A program that wants
another size names one:

```lem
#[global]
static MEMORY: Heap<4096> = Heap::new();
```

A `Heap` hands out blocks whose size is a power of two, from 16 bytes on, and keeps a list of free
ones for each size. It aligns to at most 4096. Free blocks are not joined, so ever larger requests
need room to spare. `left()` says how much was never handed out. On a Cortex-M0, AVR and MSP430,
which have no compare and swap, do not allocate in an interrupt.

Next: [Arenas](arena.md).
