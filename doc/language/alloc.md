# Memory from the heap

The cask `alloc` has the types whose size is only known at run time. It is a [standard
cask](core.md) and needs no line in `cask.lem`: a program has it as soon as it names it.

| Type      | What it is                                                 |
| --------- | ---------------------------------------------------------- |
| `Vec<T>`  | a list that grows                                          |
| `String`  | a text that grows                                          |
| `Box<T>`  | one value on the heap                                      |
| `Rc<T>`   | a value with several owners                                |
| `Arena`   | many values that end together                              |
| `Heap<N>` | an allocator over `N` bytes, for programs without a system |

Each gives its memory back when it ends. If there is no memory left, the program ends.

`Box`, `Rc`, `Vec` and `String` stand for what is in them: fields and functions of the value are
there, and a `&Vec<T>` is a `&[T]` where one is wanted.

## Lists

```rust
use alloc::{list, Vec};

#[test]
fn lists() {
    let mut v = list!(3u32, 1, 2);

    v.push(4);
    v.extend(&[5, 6]);
    v.sort();
    v[0] = 10;
    v.retain(|x| *x % 2 == 0);

    assert!(*v == [10, 2, 4, 6] && v.contains(&4));
    same!(v.pop(), Some(6));

    let mut sum = 0;

    for x in &v {
        sum += *x;
    }

    same!(sum, 16);
}

#[test]
fn made() {
    let mut empty = Vec::<u8>::new();
    let squares = Vec::from(core::iter::map(0..4, |x| x * x));

    empty.reserve(100);
    assert!(empty.is_empty() && *squares == [0, 1, 4, 9]);
}
```

| Of a `Vec<T>` |                                                                                                       |
| ------------- | ----------------------------------------------------------------------------------------------------- |
| makes one     | `Vec::<T>::new()`, `Vec::with(n)` with room for `n`, `Vec::of([a, b])`, `Vec::from(g)`, `list!(a, b)` |
| adds          | `push insert extend`                                                                                  |
| removes       | `pop remove swap_remove truncate clear retain`                                                        |
| gives away    | `each()`, a generator of the elements                                                                 |
| memory        | `capacity reserve shrink`                                                                             |

All that [slices](core.md#slices) can do, a list can do. A list of references needs nothing special:
`v` borrows [what it holds](ownership.md#references-in-containers).

## Texts

```rust
use alloc::{format, String};

#[test]
fn texts() {
    let mut s = String::from("a");

    s += " text";
    s.push('!');
    writeln!(&mut s, 1 + 1);
    assert!(*s == *"a text!2\n" && s.trim().ends_with("2"));

    let t = format!("n = ", 5, ", ", true);

    assert!(*t == *"n = 5, true" && t.len() == 11);
}
```

`*s` is the `str` in it, and all [functions of texts](core.md#texts-and-numbers) work on `s`. There
are also `push`, which adds one character, `truncate` and `clear`.

## One value

A type can contain itself only behind a `Box`:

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

`*b` is the value, and `into()` takes it out.

## Several owners

`clone()` of an `Rc` makes another owner of the same value, which ends with the last of them:

```rust
use alloc::Rc;

#[test]
fn shared() {
    let mut a = Rc::new(5u32);
    let b = a.clone();

    assert!(*b == 5 && a.owners() == 2 && a.is_same(&b));

    // Nobody changes what others see.
    assert!(a.get_mut().is_none());
}
```

Two values that own each other in a circle never end. Use an `Arena` for such a graph. An `Rc`
belongs to one thread.

## Arenas

An `Arena` hands out memory by moving an address forward, and gives all of it back at once. This is
the fastest way to make many small values, and they can point to one another:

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

`put(x)` stores a value, `copy(&a)` the elements of a slice, and `text(s)` a text. `reset()` begins
again with the same memory, and is an error while something from the arena is still used. The values
are not dropped, so give an arena nothing that has to be.

`Arena::with(&a)` takes its memory from the allocator `a`. The compiler does not follow this, so it
needs `#[unsafe(mem)]`: keep `a` alive for as long as the arena.

## Your own allocator

All memory of these types comes from one `static` with `#[global]`. With a library for C it is
`Libc`, which calls `malloc`. A program can have its own, which replaces that one everywhere, also
in the casks that it uses:

```rust
use alloc::{heap, list, Alloc, Libc};

struct Counting {
    inner: Libc,
    now: atomic<usize>,
}

impl Alloc for Counting {
    fn alloc(&self, size: usize, align: usize) -> *mut u8 {
        self.now.add(size);
        self.inner.alloc(size, align)
    }

    fn resize(&self, at: *mut u8, old: usize, new: usize, align: usize) -> *mut u8 {
        heap::moved(self, at, old, new, align)
    }

    fn free(&self, at: *mut u8, size: usize, align: usize) {
        self.now.sub(size);
        self.inner.free(at, size, align);
    }
}

#[global]
static COUNTING: Counting = Counting {
    inner: Libc {},
    now: atomic::new(0),
};

#[test]
fn counted() {
    let v = list!(1u32, 2, 3);

    same!(COUNTING.now.load(), 12);
}
```

- `alloc` returns null if there is no memory left. `size` is never 0, and `align` is a power of two.
- `resize` and `free` get the size and the alignment from before, so an allocator need not store
  them.
- `heap::moved(self, at, old, new, align)` is a `resize` for an allocator without a better one.
- Only the program chooses the allocator. A library that has its own `#[global]` would decide for
  all, so this is an error.

## Without a library for C

In WebAssembly and on a microcontroller, memory comes from a `Heap`, a static region of the program:
1 MiB in WebAssembly, 64 KiB elsewhere, and 1 KiB with addresses of 16 bits. It only takes space if the program allocates. A program
chooses another size like any other allocator:

```text
#[global]
static MEMORY: Heap<4096> = Heap::new();
```

A `Heap` hands out blocks whose size is a power of two, from 16 bytes on, and keeps a list of the
free ones for each size. It aligns to at most 4096. Free blocks are not joined again, so a program
that asks for ever larger ones needs room to spare. `left()` tells how much of the region no block
has been made of. On a Cortex-M0, AVR and MSP430, which have no compare and swap, do not allocate in an interrupt.
