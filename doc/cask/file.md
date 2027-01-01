# Files

Read and write files, ask what is known of them, and remove them. They are in `std::file`.

```rust
use std::{dir, file, path};

fn main() -> Result<(), std::Error> {
    let folder = dir::temp()?;
    let hello = path::join(&folder, "hello.txt");

    file::write(&hello, "Hello\n".bytes())?;
    print!("{}", file::text(&hello)?);
    Ok(())
}
```

```text
Hello
```

What can fail returns a `Result` with an [`Error`](os.md#errors) of the system, so
[`?`](../tour/errors.md) works with all of it. Paths are UTF-8, also on Windows.

## Whole files

| Function               | What it does                                | Fails when                  |
| ---------------------- | ------------------------------------------- | --------------------------- |
| `read(path)`           | the bytes, as a `Vec<u8>`                   | there is no file            |
| `text(path)`           | the text                                    | it is not UTF-8 (`INVALID`) |
| `lines(path)`          | the lines, one `Result<Str, Error>` each    | gives the error and ends    |
| `write(path, bytes)`   | makes the file, in place of one             | the folder is missing       |
| `replace(path, bytes)` | the same in one step, so nobody sees a part | the folder is missing       |
| `append(path, bytes)`  | adds behind what is there, or makes it      | the folder is missing       |
| `copy(from, to)`       | a second file with content and permissions  | `from` is missing           |
| `rename(from, to)`     | another name, in place of a file with it    | they are on different disks |
| `remove(path)`         | removes a file, a link or an empty folder   | a folder that is not empty  |
| `exists(path)`         | whether there is something with the name    | never; returns `false`      |

`lines` reads the file as you go, so a large one needs little memory:

```rust
use std::{dir, file, path};

fn main() -> Result<(), std::Error> {
    let folder = dir::temp()?;
    let list = path::join(&folder, "list");

    file::write(&list, "one\n".bytes())?;
    file::append(&list, "two\n".bytes())?;

    for line in file::lines(&list) {
        println!("got {}", line?);
    }

    Ok(())
}
```

```text
got one
got two
```

## Links and permissions

| Function                  | What it does                        |
| ------------------------- | ----------------------------------- |
| `link(from, to)`          | a second name for the same file     |
| `symlink(target, path)`   | a link at `path` that says `target` |
| `set_readonly(path, yes)` | forbids writing, or allows it again |
| `touch(path)`             | makes it as new as if written now   |

A `link` is another name, so a change through one shows through the other, and the file stays until
both are removed. `symlink` keeps the text of `target`: a relative one is read from the folder of
the link. `set_readonly` does not stop the root of a Unix. On Windows, making a symlink needs the
developer mode or the rights of an administrator.

```rust
use std::{dir, file, path};

#[test]
fn second_names() {
    let folder = dir::temp().get();
    let (a, b) = (path::join(&folder, "a"), path::join(&folder, "b"));

    file::write(&a, "x".bytes()).get();
    file::link(&a, &b).get();
    file::write(&a, "xy".bytes()).get();
    same!(file::text(&b).get(), "xy");

    file::set_readonly(&a, true).get();
    file::set_readonly(&a, false).get();
    assert!(file::info(&a).get().writable);
}
```

## What is known of a file

`info(path)` returns an `Info`. A link is told of itself, not of what it leads to.

| Field                  | What it is                                   |
| ---------------------- | -------------------------------------------- |
| `size`                 | the bytes                                    |
| `modified`, `accessed` | nanoseconds since 1970, as [`time`](time.md) |
| `kind`                 | `Kind::File`, `Folder`, `Link` or `Other`    |
| `writable`             | whether it can be written                    |
| `mode`, `dev`, `ino`   | permissions and numbers of the system        |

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

## File

A `File` goes through a file step by step. It is a [`Buffered`](io.md#buffered) stream over a
`Handle`, the number that the system has for the file. It keeps 16 KiB, and closes itself when it
ends.

| Function                                       | What it does                         |
| ---------------------------------------------- | ------------------------------------ |
| `File::open(path)`                             | reads a file                         |
| `File::create(path)`                           | writes an empty one                  |
| `File::append(path)`                           | writes behind what is there          |
| `File::input()`                                | what is typed or piped in            |
| `File::output()`                               | the output, as bytes                 |
| `seek(at)`                                     | jumps to a byte                      |
| `size()`                                       | the bytes of the file                |
| `line`, `read`, `fill`, `rest`, `put`, `flush` | as for every [stream](io.md#streams) |

`write!(&mut file, "n = ", n)` works too. `write!` returns nothing, so call `flush` at the end to
hear of a full disk.

```rust
use std::{dir, file::File, path};

fn main() -> Result<(), std::Error> {
    let folder = dir::temp()?;
    let log = path::join(&folder, "log");
    let mut to = File::create(&log)?;

    for n in 1..4 {
        writeln!(&mut *to, "entry {n}");
    }

    to.flush()?;

    let mut from = File::open(&log)?;

    from.seek(8)?;
    println!("{}", alloc::Str::lossy(&from.rest()?).trim());
    Ok(())
}
```

```text
entry 2
entry 3
```

## Temporary files

`file::temp()` makes an empty file with a name that nobody has, in the folder of the system for
such files. Only its owner can read it. It is removed when the value ends, and stands for its path,
a `&str`.

## Costs

A read or write of a whole file is a few calls of the system. A `File` costs one call for each 16
KiB; `read` and `put` of parts that large go straight to the system. A program that only reads does
not carry the code to write.

## Common mistakes

- `File::create` empties the file at once; use `append` to keep what it has.
- A `File` that is still alive holds what was not sent. Drop it, or call `flush`, before another
  program or `file::text` reads the file.

Next: [Folders](dir.md).
