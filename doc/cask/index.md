# The standard casks

On this page: what comes with LEM, and what you need to write to use it.

| Cask              | What it has                         | To use it                        |
| ----------------- | ----------------------------------- | -------------------------------- |
| [`core`](core.md) | `Option`, traits, texts and numbers | nothing                          |
| [`std`](std.md)   | printing, files, the network        | nothing, if there is a C library |
| [`alloc`](vec.md) | lists, texts, maps on the heap      | `use alloc::Vec;`                |
| [`json`](json.md) | JSON                                | `use json::Json;`                |

A cask that no `use` names is not even read, so it costs nothing.

`core` takes no memory and needs no library. `std` is not there on bare metal. `alloc` takes memory
from a [heap](heap.md#your-own-allocator), which a program can replace.

The casks are small; [What LEM does not do yet](../limits.md) lists what is missing.

## Pages

| Page                              | About                                           |
| --------------------------------- | ----------------------------------------------- |
| [core](core.md)                   | names that are always there, `Option`, `Result` |
| [Texts](text.md)                  | what a `str` and a byte can do                  |
| [Widths and digits](form.md)      | columns, `hex`, a number of digits              |
| [Numbers](num.md)                 | integers and floats                             |
| [Slices](slices.md)               | arrays and lists: search, sort, split           |
| [Iterators](iter.md)              | `map`, `filter`, `sum` over generators          |
| [std](std.md)                     | printing, floats, lines                         |
| [Files and the system](sys.md)    | files, arguments and programs                   |
| [Time and dates](time.md)         | clocks and dates                                |
| [Random numbers](rand.md)         | dice and secrets                                |
| [The terminal](term.md)           | its size and colors                             |
| [The network](net.md)             | connections, datagrams, names                   |
| [Threads](thread.md)              | threads, locks and channels                     |
| [json](json.md)                   | reading and writing JSON                        |
| [Math](math.md)                   | `sin`, `ln`, `pow`                              |
| [Vec](vec.md)                     | a list that grows                               |
| [Str](str.md)                     | a text that grows                               |
| [Map, Set and Deque](maps.md)     | tables and queues                               |
| [Box, Rc and allocators](heap.md) | one value on the heap, shared values            |
| [Arenas](arena.md)                | many values that end together                   |
| [Your own core](owncore.md)       | replacing `core`                                |

Next: [core](core.md).
