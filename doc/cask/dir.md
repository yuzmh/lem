# Folders

Make, list, walk and remove folders. They are in `std::dir`.

```rust
use std::{dir, file, path};

fn main() -> Result<(), std::Error> {
    let top = dir::temp()?;

    dir::make(&path::join(&top, "a/b"))?;
    file::write(&path::join(&top, "c"), "".bytes())?;

    for name in &dir::list(&top)? {
        println!("{name}");
    }

    Ok(())
}
```

```text
a
c
```

## Functions

| Function       | What it does                                      | Returns or fails                 |
| -------------- | ------------------------------------------------- | -------------------------------- |
| `make(path)`   | makes a folder, and those above it                | fine if it is there already      |
| `remove(path)` | removes it with all in it; links are not followed | `MISSING` if there is none       |
| `list(path)`   | the names in a folder, in order of their bytes    | `Vec<Str>`, without `.` and `..` |
| `walk(path)`   | all in it, also in folders in it                  | a generator of `Result<Entry>`   |
| `temp()`       | a new folder that is removed at its end           | a `Temp`, which is its path      |
| `here()`       | the current folder                                | `Result<Str, Error>`             |
| `go(path)`     | changes the current folder                        | for all to come                  |

`remove` expects that no other program changes the folder while it works.

## Walking

`walk` is a [generator](../tour/iter.md): it reads a folder only when it gets there. Each `Entry`
has a `path` and a `kind` (`Kind::File`, `Folder`, `Link` or `Other`). A folder comes before what
is in it. What cannot be read gives an error, and the walk goes on.

```rust
use std::{dir, file, path};

fn main() -> Result<(), std::Error> {
    let top = dir::temp()?;

    dir::make(&path::join(&top, "src"))?;
    file::write(&path::join(&top, "src/main.me"), "".bytes())?;

    for entry in dir::walk(&top) {
        let entry = entry?;

        println!("{} {}", path::name(&entry.path), entry.kind == dir::Kind::Folder);
    }

    Ok(())
}
```

```text
src true
main.me false
```

## The current folder

A relative path is read from the current folder, which `go` changes for the whole program, also for
other threads. A library should not call it.

## Common mistakes

- `file::remove` only removes an empty folder. `dir::remove` removes all in it: check the path.
- `list` gives names, not paths. Use [`path::join`](path.md) to open one.

Next: [Paths](path.md).
