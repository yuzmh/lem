# Files and the system

On this page: files, folders, arguments, other programs, time and random numbers.

These are modules of [`std`](std.md). A program that names none of them does not even read them.
What can fail returns a `Result` with an [`Error`](#errors) of the system, so
[`?`](../tour/errors.md) works with all of it.

## Files

Functions of `std::file` work on a whole file:

| Function             | Result or effect                                  |
| -------------------- | ------------------------------------------------- |
| `text(path)`         | the text, which has to be UTF-8                   |
| `read(path)`         | the bytes, as a `Vec<u8>`                         |
| `write(path, bytes)` | makes the file, in place of one that was there    |
| `rename(from, to)`   | gives it another name                             |
| `remove(path)`       | removes it, or an empty folder                    |
| `exists(path)`       | whether there is a file or a folder with the name |
| `folder(path)`       | makes a folder                                    |
| `list(path)`         | the names in a folder, in order                   |

```rust
use std::{file, sys::Error};

fn main() -> Result<(), Error> {
    file::write("hello.txt", "Hello\n".bytes())?;

    for name in &file::list(".")? {
        println!(&**name);
    }

    print!(&*file::text("hello.txt")?);
    file::remove("hello.txt")
}
```

A `File` goes through one step by step. It closes itself when it ends.

| Function                                   | Result or effect                                |
| ------------------------------------------ | ----------------------------------------------- |
| `File::open(path)`                         | reads a file                                    |
| `File::create(path)`, `File::append(path)` | writes a new one, or behind what is there       |
| `File::input()`                            | reads what is typed                             |
| `line()`                                   | the next line, or `None` at the end             |
| `read(&mut bytes)`                         | how many bytes it read; fewer are the last ones |
| `rest()`                                   | all bytes that are left                         |
| `put(bytes)`                               | writes them                                     |
| `flush()`                                  | sends what is kept, and tells if all went well  |
| `size()`, `seek(at)`                       | the size, and a jump to a byte                  |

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

## Arguments and the environment

| Function of `std::env` | Result or effect                                     |
| ---------------------- | ---------------------------------------------------- |
| `args()`               | the command line, with the name of the program first |
| `var(name)`            | a variable of the environment, as an `Option`        |
| `exit(code)`           | ends the program; nothing is dropped                 |

```rust
use std::env;

fn main() {
    let all = env::args();

    println!(all.len(), " words, the first is ", &*all[0]);

    if let Some(home) = env::var("HOME") {
        println!("home is ", &*home);
    }
}
```

## Other programs

`Command` runs a program. Its arguments go to it as they are, without a shell, so a space or a `$`
has no meaning. `run()` returns the code when the program has ended, and `output()` also what it
wrote.

```rust
use alloc::Str;
use std::proc::Command;

#[test]
fn says() {
    let said = Command::new("echo").arg("a  b").output().get();

    same!(said.code, 0);
    same!(&*Str::lossy(&said.bytes), "a  b\n");
}
```

## Time, random numbers and the terminal

These have pages of their own: [time and dates](time.md), [random numbers](rand.md) and
[the terminal](term.md).

## Errors

A `std::sys::Error` prints as the system says it, such as `No such file or directory`. `code()` is
its number, and `Error::MISSING`, `DENIED`, `EXISTS` and `INVALID` are the usual ones. `INVALID`
also stands for a text that is not UTF-8, or a path with a zero in it.

## Systems

This is for systems like Unix. It compiles for all of them, and is tested on Linux on x86-64.

Next: [Time and dates](time.md).
