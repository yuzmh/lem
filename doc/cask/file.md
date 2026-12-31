# Files and folders

On this page: files, what is known of them, folders and paths.

These are the modules `file`, `dir` and `path` of [`std`](std.md). What can fail returns a `Result`
with an [`Error`](sys.md#errors) of the system, so [`?`](../tour/errors.md) works with all of it.
They work on systems like Unix, on Windows and in WebAssembly with WASI. Paths are UTF-8 on all of
them.

## Files

Functions of `std::file` work on a whole file:

| Function             | Result or effect                                         |
| -------------------- | -------------------------------------------------------- |
| `text(path)`         | the text, which has to be UTF-8                          |
| `read(path)`         | the bytes, as a `Vec<u8>`                                |
| `write(path, bytes)` | makes the file, in place of one that was there           |
| `copy(from, to)`     | a second file with the same content and permissions      |
| `rename(from, to)`   | gives it another name, in place of a file with that name |
| `remove(path)`       | removes a file, a link or an empty folder                |
| `exists(path)`       | whether there is a file or a folder with the name        |
| `info(path)`         | [what is known of it](#what-is-known-of-a-file)          |
| `temp()`             | a new empty file, [removed at its end](#temporary-files) |

```rust
use std::{dir, file, path, sys::Error};

fn main() -> Result<(), Error> {
    let folder = dir::temp()?;
    let hello = path::join(&folder, "hello.txt");

    file::write(&hello, "Hello\n".bytes())?;
    print!(&*file::text(&hello)?);
    file::remove(&hello)
}
```

## File

A `File` goes through one step by step. It keeps 16 KiB to read ahead or before it writes, and
closes itself when it ends.

| Function                                   | Result or effect                                |
| ------------------------------------------ | ----------------------------------------------- |
| `File::open(path)`                         | reads a file                                    |
| `File::create(path)`, `File::append(path)` | writes a new one, or behind what is there       |
| `File::input()`                            | the standard input                              |
| `line()`                                   | the next line, or `None` at the end             |
| `read(&mut bytes)`                         | how many bytes it read; fewer are the last ones |
| `rest()`                                   | all bytes that are left                         |
| `put(bytes)`                               | writes them                                     |
| `flush()`                                  | sends what is kept, and tells if all went well  |
| `size()`, `seek(at)`                       | the size, and a jump to a byte                  |

What a `File` still keeps is written when it ends. [`env::exit`](sys.md) drops nothing, so call
`flush` before it. Since `File::input()` reads ahead, keep one for as long as you read the input.

This program numbers the lines that it gets:

```rust
use std::{file::File, sys::Error};

fn main() -> Result<(), Error> {
    let mut input = File::input();
    let mut n = 1;

    while let Some(line) = input.line()? {
        println!(n, ": ", line);
        n += 1;
    }

    Ok(())
}
```

A `File` is also a [`Write`](text.md#writing), so `write!(&mut file, "n = ", n)` works. `write!`
returns nothing, so call `flush` at the end to hear of a full disk.

## What is known of a file

`file::info(path)` returns an `Info`:

| Field                  | What it is                                        |
| ---------------------- | ------------------------------------------------- |
| `size`                 | the bytes                                         |
| `modified`, `accessed` | nanoseconds since 1970, as [`time::unix`](sys.md) |
| `kind`                 | `Kind::File`, `Folder`, `Link` or `Other`         |
| `writable`             | whether it can be written                         |

A link is told of itself, not of what it leads to.

```rust
use std::file;

#[test]
fn known() {
    let temp = file::temp().get();

    file::write(&temp, "12345".bytes()).get();

    let info = file::info(&temp).get();

    assert!(info.size == 5 && info.kind == file::Kind::File && info.writable);
}
```

## Temporary files

`file::temp()` makes an empty file, and `dir::temp()` an empty folder, with a name that nobody has,
in the folder of the system for such files. Only their owner can read them. Both are removed when
they are dropped, the folder with all in it. They stand for their path, a `&str`.

## Folders

| Function of `std::dir` | Result or effect                                    |
| ---------------------- | --------------------------------------------------- |
| `make(path)`           | makes a folder, and all above it that are not there |
| `remove(path)`         | removes it with all in it; links are not followed   |
| `list(path)`           | the names in a folder, in order                     |
| `walk(path)`           | all in it, also in the folders in it                |
| `temp()`               | a new folder, removed at its end                    |
| `here()`, `go(path)`   | the current folder, and another one for all to come |

`walk` is a [generator](../tour/iter.md). It gives an `Entry` with its `path` and its `kind` for
each, a folder before what is in it, and an error for what cannot be read.

```rust
use std::{dir, file, path, sys::Error};

#[test]
fn folders() {
    let top = dir::temp().get();

    dir::make(&path::join(&top, "a/b")).get();
    file::write(&path::join(&top, "a/c"), "".bytes()).get();

    let mut n = 0;

    for entry in dir::walk(&top) {
        assert!(entry.ok());
        n += 1;
    }

    assert!(n == 3 && dir::list(&top).get().len() == 1);
    dir::remove(&path::join(&top, "a")).get();
}
```

`dir::remove` expects that no other program changes the folder while it works.

## Paths

Functions of `std::path` only look at the text, except `full`. Names are parted by `/`, and on
Windows also by `\`, with drives such as `C:` and shares such as `\\server\share`.

| Function        | For `a/b.tar.gz` | What it gives                           |
| --------------- | ---------------- | --------------------------------------- |
| `name(p)`       | `b.tar.gz`       | the last name                           |
| `stem(p)`       | `b.tar`          | the name without its ending             |
| `ext(p)`        | `gz`             | what is behind the last `.` of the name |
| `parent(p)`     | `a`              | the path without its last name          |
| `join(p, more)` |                  | `more` in the folder `p`                |
| `full(p)`       |                  | from the root, without `.` and `..`     |

```rust
use std::path;

#[test]
fn parts() {
    same!(path::name("a/b.tar.gz"), "b.tar.gz");
    same!(path::ext("a/b.tar.gz"), "gz");
    same!(path::parent("a/b.tar.gz"), "a");
    assert!(path::full("x/../y").get().ends("y"));
}
```

`join` returns `more` itself if it starts at a root. `full` reads `..` as text, so a link in front
of it is not followed.

Next: [Programs and the system](sys.md).
