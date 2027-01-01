# The standard casks

Melo comes with five casks. A cask that no `use` names is not read, so it costs nothing.

```text
  your program
      |
      +-- std        printing, files, folders, programs, time, network, threads
      |    |
      |    +-- alloc      Vec, Str, Map, Box: what takes memory from the heap
      |    +-- os         the thin functions that call the system
      |          |
      +-- json   |         JSON texts
      |          |
      +----------+-- core   Option, Result, traits, numbers, texts, iterators
```

| Cask              | What it has                         | To use it                        |
| ----------------- | ----------------------------------- | -------------------------------- |
| [`core`](core.md) | `Option`, traits, texts and numbers | nothing                          |
| [`std`](std.md)   | the comfortable layer over a system | nothing, if there is a C library |
| [`alloc`](vec.md) | lists, texts, maps on the heap      | `use alloc::Vec;`                |
| [`os`](os.md)     | the calls of the system             | `use os::file;`                  |
| [`json`](json.md) | JSON                                | `use json::Json;`                |

`core` takes no memory and needs no library. `alloc` takes memory from a
[heap](arena.md#your-own-allocator), which a program can replace. `os` is the only cask that calls
C: a program that wants the comfort uses `std`, which is written on `os`.

A first program needs no `use` and no setting:

```rust
fn main() {
    println!("hello");
}
```

The casks are small; [What Melo does not do yet](../limits.md) lists what is missing.

## Where to look

| Topic                                       | Page                                                                                                                          |
| ------------------------------------------- | ----------------------------------------------------------------------------------------------------------------------------- |
| printing and reading what is typed, buffers | [Input and output](io.md)                                                                                                     |
| files                                       | [Files](file.md)                                                                                                              |
| folders                                     | [Folders](dir.md)                                                                                                             |
| paths as texts                              | [Paths](path.md)                                                                                                              |
| running other programs, ending this one     | [Programs](proc.md)                                                                                                           |
| the command line and variables              | [Environment](env.md)                                                                                                         |
| clocks, waiting, dates                      | [Time](time.md)                                                                                                               |
| random numbers                              | [Random numbers](rand.md)                                                                                                     |
| colors and the cursor                       | [The terminal](term.md)                                                                                                       |
| `Tcp`, `Udp`, names                         | [The network](net.md)                                                                                                         |
| threads                                     | [Threads](thread.md)                                                                                                          |
| locks, channels, barriers                   | [Sharing](sync.md)                                                                                                            |
| `sin`, `ln`, `pow`                          | [Math](math.md)                                                                                                               |
| floats as texts                             | [Floats](floats.md)                                                                                                           |
| `Vec`, `Str`                                | [Vec](vec.md), [Str](str.md)                                                                                                  |
| `Map`, `Set`, `Dict`, `Tree`, `Bits`        | [Maps and sets](maps.md)                                                                                                      |
| `Intern`, `Pool`, `Small`, `Table`          | [Names, ids and short lists](names.md)                                                                                        |
| `Deque`, `Priority`                         | [Queues](deque.md)                                                                                                            |
| `Box`, `Rc`, `Arc`                          | [Box, Rc and Arc](heap.md)                                                                                                    |
| `Arena`, `Heap`, your own allocator         | [Arenas and allocators](arena.md)                                                                                             |
| the calls of the system                     | [os](os.md)                                                                                                                   |
| the types that are always there             | [core](core.md), [Texts](text.md), [Numbers](num.md), [Slices](slices.md), [Iterators](iter.md), [Widths and digits](form.md) |
| replacing `core`                            | [Your own core](owncore.md)                                                                                                   |
| JSON                                        | [json](json.md)                                                                                                               |

Next: [core](core.md).
