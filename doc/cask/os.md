# os

The thin functions that call the system. They are the only part of the casks that calls C. Programs
normally use [`std`](std.md), which is written on them; use `os` for a file number, or a call that
`std` does not wrap.

```rust
use os::{file, temp};

fn main() -> Result<(), os::Error> {
    let path = temp::new_file()?;
    let at = file::open(&path, file::How::Create)?;

    file::write_all(at, "hi\n".bytes())?;
    file::close(at);
    file::remove(&path)
}
```

The same names are on all systems. A program that names no part of `os` does not read it.

## Errors

`os::Error`, also `std::Error`, is why a call failed. It prints as the system says it, such as
`No such file or directory`.

| Item                             | What it is                                               |
| -------------------------------- | -------------------------------------------------------- |
| `Error::MISSING`                 | there is no such file or program                         |
| `Error::DENIED`, `Error::EXISTS` | no permission; it is there already                       |
| `Error::INVALID`                 | a wrong value, or a text that is not UTF-8 or has a zero |
| `Error::AGAIN`                   | try again                                                |
| `code()`                         | the number, which differs between systems                |
| `Error::new(n)`, `Error::last()` | one from a number, or of the last call                   |

On Windows, a reason that C has no number for has that of Windows below zero.

```rust
use os::{file, Error};

#[test]
fn missing() {
    same!(file::open("/no/such/file", file::How::Read).error(), Some(Error::MISSING));
}
```

## Modules

| Module       | What it has                                        |
| ------------ | -------------------------------------------------- |
| `os::file`   | files by number, folders, info                     |
| `os::temp`   | names that nobody has: `new_file`, `new_folder`    |
| `os::env`    | arguments and variables, as [`std::env`](env.md)   |
| `os::proc`   | processes and pipes                                |
| `os::net`    | sockets, not on WASI                               |
| `os::thread` | threads and waiting, as [`std::thread`](thread.md) |
| `os::time`   | clocks: `now`, `unix`, `sleep`                     |
| `os::rand`   | `random(&mut bytes)`                               |
| `os::term`   | `tty`, `size`, `ansi`                              |
| `os::dll`    | libraries that are loaded while the program runs   |

The files of the casks for one system are chosen by [`when`](../ref/when.md), so what is not
there for a system does not compile.

## Files by number

| Function                                                                              | What it does                                  |
| ------------------------------------------------------------------------------------- | --------------------------------------------- |
| `open(path, how)`                                                                     | a number; `How::Read`, `Create`, `Append` ... |
| `read(at, &mut b)`                                                                    | how many bytes came, 0 at the end             |
| `write(at, b)`, `write_all`                                                           | writes some, or all                           |
| `drain(at, &mut v)`                                                                   | adds all that is left to a `Vec<u8>`          |
| `seek(at, n, from)`                                                                   | jumps; `from` is 0 start, 1 here, 2 end       |
| `close(at)`                                                                           | closes it: nothing else does                  |
| `input()`                                                                             | the number of the input                       |
| `output()`                                                                            | the number of the output                      |
| `info(path, follow)`                                                                  | an [`Info`](file.md#what-is-known-of-a-file)  |
| `read_dir(path)`, `make_dir`                                                          | a folder to step through, and a new folder    |
| `here`, `go`, `absolute`                                                              | the current folder and full paths             |
| `remove`, `rename`, `copy`                                                            | as in [`std::file`](file.md)                  |
| `link`, `symlink`, `set_readonly`, `touch`, `exists`, `writable`, `temp_dir`, `issep` |                                               |

A number that is not closed stays open until the program ends.

## The other modules

These are what `std` is built on. Their shapes are those of the system, so most programs never
need them.

| In `os::proc`                | What it does                                               |
| ---------------------------- | ---------------------------------------------------------- |
| `spawn(words, dir, ..)`      | starts a program, and returns its `Process` and its output |
| `Process`                    | `id`, `wait`, `kill`                                       |
| `joined(vars)`, `fed(bytes)` | the environment and the input for `spawn`, as a `Feed`     |
| `piped_from(number)`         | an output as the input of the next program                 |
| `exit(code)`, `id()`         | as in [`std::proc`](proc.md)                               |

| In `os::net`                                            | What it does                              |
| ------------------------------------------------------- | ----------------------------------------- |
| `lookup(name)`, `each(place, ..)`                       | the addresses of a name or a place        |
| `socket`, `connect`, `bind`, `serve`, `accept`, `close` | one socket                                |
| `give(s, from, to)`, `take(s, to, from)`                | sends and gets bytes                      |
| `name`, `numbers`, `text`                               | an address as bytes, numbers or a text    |
| `limit(s, nanos)`, `done_writing(s)`                    | a time limit, and the end of what is sent |
| `resolve`                                               | what `each` uses to ask the system        |

| Elsewhere                          | What it does                                             |
| ---------------------------------- | -------------------------------------------------------- |
| `os::thread::spawn`, `join`        | a thread, and waiting for its end                        |
| `os::thread::wait`, `wake`         | sleeping on an `Atomic<u32>` that another thread changes |
| `os::thread::processors()`         | what [`thread::count`](thread.md) returns                |
| `os::io::send`, `flush`, `getchar` | the output and the input of C                            |
| `os::env::marked(name)`            | whether a variable is there and not empty                |
| `os::env::vars_all`                | all variables, on Windows                                |
| `os::error::message(code)`         | the text of an error number                              |

`os::dll::Dll::open(file)` loads a library while the program runs, and `get::<F>(name)` finds a
function in it. Nobody can check that the function is an `F`, so this needs `unsafe`. Both
return a `Result`, and the library stays until the program ends.

```rust
use os::dll::Dll;

#[when(os == "linux")]
const FILE: &str = "libc.so.6";

#[when(os == "macos")]
const FILE: &str = "libSystem.dylib";

#[when(os == "windows")]
const FILE: &str = "msvcrt.dll";

#[when(os == "freebsd")]
const FILE: &str = "libc.so.7";

fn main() -> Result<(), os::Error> {
    let libc = Dll::open(FILE)?;
    let abs = unsafe { libc.get::<fn(i32) -> i32>("abs") }?;

    println!("{}", abs(-3));
    Ok(())
}
```

`os::heap` has `malloc`, `realloc` and `free`, which `alloc` uses. `os::float` has `fixed`, and
`double` and `single` to read a float from text. `os::math` has the functions of C behind
[`std::math`](math.md): `sin cos tan asin acos atan atan2 sinh cosh tanh exp exp2 log log2 log10
expm1 log1p pow cbrt hypot`, each also with an `f` at its end for `f32`, such as `sinf`.
`os::file::keep_mode`, `lseek`, `open_at`, `opendir`, `readdir` and `os::c::again` are the raw
calls of C. `wide::from_wide` and `until_zero` turn the text of Windows into UTF-8.

## Systems

| System                    | What is there                                                  |
| ------------------------- | -------------------------------------------------------------- |
| Linux                     | all, tested on x86-64 and x86                                  |
| Windows                   | all, tested on x86-64 under Wine                               |
| WebAssembly with WASI     | no `net`, no programs but `exit`, no threads                   |
| macOS, BSD, Solaris, etc. | compiles; `std`'s tests run on macOS and FreeBSD in CI         |
| Android                   | compiles, not tested; `info`, `copy` and `dir` need version 11 |

Next: [json](json.md).
