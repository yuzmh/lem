# Pages

`std::pages` has files and zeros as memory that the system gives page by page. A page is only read,
or taken, when the program looks at it.

```melo
use std::pages::View;

let all = #[unsafe(mem)] View::of("words.txt")?;
let lines = all.iter().filter(|c| **c == '\n').count();
```

`View::of` and `Pages::of` need `#[unsafe(mem)]`: you promise that nobody else changes the file
while it is memory. If a program makes it shorter, the system may end yours.

| Function          | What it gives                                                     |
| ----------------- | ----------------------------------------------------------------- |
| `View::of(path)`  | the bytes of a file, to read                                      |
| `Pages::of(path)` | the bytes of a file, which changes with them; not on WASI         |
| `Pages::new(n)`   | `n` zeros, which take memory only where the program writes        |
| `sync()`          | waits until the file has all changes, which otherwise comes later |

Both are slices, and go back to the system at their end. It works on Linux, macOS, the BSDs, Solaris
and Windows. WASI cannot do it, so there `View` reads the file into memory.

## When to use it

Pages help with large files, and with those of which you need only a part. For small ones,
[`file::read`](file.md) is faster, as each new piece of memory costs the system some time. Measured
on Linux, both as a whole:

| Size   | `file::read` | `View::of` |
| ------ | ------------ | ---------- |
| 3 KB   | 4 us         | 6 us       |
| 30 KB  | 7 us         | 10 us      |
| 1.2 MB | 168 us       | 126 us     |
| 2 MB   | 320 us       | 286 us     |

Next: [Paths](path.md).
