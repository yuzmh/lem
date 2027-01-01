# Input and output

Printing to the output, reading what is typed, and reading or writing anything that moves bytes
with one set of functions.

```rust
fn main() {
    print!("a");
    println!("b {}", 3);
    eprintln!("this goes to the output for errors");
}
```

It prints `ab 3` on the output.

## Printing

`println!` writes a [text with holes](form.md) and ends the line. A value of your own type needs
[`Debug`](../tour/derives.md).

```rust
#[derive(Debug)]
struct Point {
    x: i32,
    y: i32,
}

fn main() {
    println!("at {}", Point { x: 1, y: -2 });
}
```

```text
at Point { x: 1, y: -2 }
```

The library for C sends a line at a time to a terminal, and larger parts to a file or a pipe. A
question without an end of the line needs `std::flush()` before the program waits.

## Reading a line

`input()` reads the next line that is typed, without its end. It gives `None` at the end of the
input. It sends what was printed first, so a question shows before the answer.

```rust
fn main() -> Result<(), std::Error> {
    print!("name? ");

    while let Some(name) = input()? {
        println!("hello, {name}");
    }

    Ok(())
}
```

For a lot of input, `File::input()` below is faster: it reads ahead 16 KiB.

## Streams

A `Stream` is something that gives bytes, takes them, or both. A [file](file.md#file), a
[`Tcp`](net.md) connection and a `Buffered` one are streams. They have these functions:

| Function        | What it does                       | Returns                |
| --------------- | ---------------------------------- | ---------------------- |
| `read(&mut b)`  | waits for some bytes               | how many; 0 at the end |
| `fill(&mut b)`  | reads until `b` is full or the end | how many there are     |
| `rest()`        | reads all that is left             | a `Vec<u8>`            |
| `put(bytes)`    | writes all of them                 | nothing, or an error   |
| `write_some(b)` | writes some of them                | how many               |
| `flush()`       | sends what is kept to be written   | nothing, or an error   |

`io::copy(&mut from, &mut to)` moves all that is left in one to the other, and returns how many
bytes. It flushes `to` at the end.

```rust
use std::{dir, file, file::File, io, path};

fn main() -> Result<(), std::Error> {
    let folder = dir::temp()?;
    let (a, b) = (path::join(&folder, "a"), path::join(&folder, "b"));

    file::write(&a, "some bytes".bytes())?;

    let mut from = File::open(&a)?;
    let mut to = File::create(&b)?;

    println!("{} bytes", io::copy(&mut *from, &mut *to)?);
    Ok(())
}
```

```text
10 bytes
```

`File` stands for a `Buffered` stream, so `&mut *file` gives that stream.

## Buffered

Each `read` or `put` of a socket or a pipe is a call of the system. `Buffered::new(stream)` keeps
16 KiB to read ahead and to write late, and adds `line()`:

| Function                | What it does                                          |
| ----------------------- | ----------------------------------------------------- |
| `Buffered::new(stream)` | wraps a stream                                        |
| `line()`                | the next line without its end, `None` behind the last |
| `stream()`              | the stream inside                                     |
| `reset()`               | sends what is kept and forgets what was read ahead    |

It is also a [`Write`](text.md#writing), so `write!` works on it. What it kept is sent by `flush`,
before the next read, and when it ends; only `flush` tells whether that went well. A line has to be
UTF-8, else the error is `INVALID`. A line can be as long as there is memory.

```rust
use std::{io::{Buffered, Stream}, net::{Listener, Tcp}, thread};

#[test]
fn lines_over_a_connection() {
    let server = Listener::new("127.0.0.1:0").get();
    let place = alloc::fmt!("127.0.0.1:{}", server.port().get());

    thread::both(
        || {
            let mut from = Buffered::new(server.accept().get());

            same!(from.line().get(), Some("one"));
            same!(from.line().get(), Some("two"));
        },
        || {
            let mut to = Buffered::new(Tcp::new(&place).get());

            writeln!(&mut to, "one");
            writeln!(&mut to, "two");
            to.flush().get();
        },
    );
}
```

## Your own stream

Implement `read` and `write_some`, and the rest of the functions come with the trait. A stream that
can go back over bytes it gave implements `back(n)`, which `Buffered` uses to give back what it
read ahead.

```rust
use std::{io::Stream, Error};

struct Zeros;

impl Stream for Zeros {
    fn read(&mut self, to: &mut [u8]) -> Result<usize, Error> {
        to.fill(0);
        Ok(to.len())
    }

    fn write_some(&mut self, from: &[u8]) -> Result<usize, Error> {
        Ok(from.len())
    }
}

#[test]
fn filled() {
    let mut bytes = [1u8; 8];

    same!(Zeros.fill(&mut bytes).get(), 8);
    assert!(bytes == [0u8; 8]);
}
```

## Common mistakes

- Printing a question and waiting without `std::flush()`: nothing shows.
- Not calling `flush` on a `Buffered` or a `File` before [`proc::exit`](proc.md), which drops
  nothing, so what is kept is lost.
- Making a new `Buffered` around the input for each line: the one before has read ahead.

Next: [Files](file.md).
