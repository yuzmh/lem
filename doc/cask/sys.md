# Programs and the system

On this page: arguments and variables, other programs, time, random numbers and errors.

These are modules of [`std`](std.md). A program that names none of them does not even read them.

## Arguments and the environment

| Function of `std::env` | Result or effect                                     |
| ---------------------- | ---------------------------------------------------- |
| `args()`               | the command line, with the name of the program first |
| `var(name)`            | a variable of the environment, as an `Option`        |
| `vars()`               | all variables, as pairs of name and value            |
| `set(name, value)`     | sets one; needs `#[unsafe(mem)]`                     |
| `home()`               | the folder of the user                               |
| `exit(code)`           | ends the program; nothing is dropped                 |

```rust
use std::env;

fn main() {
    let all = env::args();

    println!(all.len(), " words, the first is ", &*all[0]);

    if let Some(home) = env::home() {
        println!("home is ", &*home);
    }
}
```

`set` is unsafe because systems like Unix let no thread set a variable while another one reads any,
which many functions of C do. Call it before there are threads. To give another program a variable,
use `Command::env`.

## Other programs

`Command` runs a program. Its arguments go to it as they are, without a shell, so a space or a `$`
has no meaning.

| Function             | Result or effect                               |
| -------------------- | ---------------------------------------------- |
| `Command::new(name)` | a program, looked for in the folders of `PATH` |
| `arg(word)`          | adds an argument                               |
| `dir(path)`          | the folder that it runs in                     |
| `env(name, value)`   | a variable for it                              |
| `input(bytes)`       | what it reads                                  |
| `run()`              | waits for it, and returns its code             |
| `output()`           | the same, with what it wrote to its output     |
| `start()`            | a `Child` that runs beside this program        |

A `Child` has `id()`, `kill()` and `wait()`. One that is dropped goes on by itself. On systems like
Unix, a program that a signal ends has a code above 128, as in a shell.

```rust
use alloc::Str;
use std::proc::Command;

#[test]
fn says() {
    let said = Command::new("sort").input("b\na\n".bytes()).output().get();

    same!(said.code, 0);
    same!(&*Str::lossy(&said.bytes), "a\nb\n");
}
```

On Windows, the arguments are joined into one line as programs of C read it back, and batch files
are refused, since a shell would read them again. WebAssembly has no other programs, so a program
that names `std::proc` does not compile for it.

## Time

Times are nanoseconds in a `u64`. `time::SEC`, `time::MS` and `time::US` are how many a second, and
so on, has.

```rust
use std::time;

#[test]
fn measured() {
    let start = time::now();

    time::sleep(2 * time::MS);
    assert!(time::now() - start >= 2 * time::MS);
}
```

`now()` is a clock that nobody sets, to measure with. `unix()` is the time since 1970.

## Random numbers

```rust
use std::rand::Rand;

#[test]
fn dice() {
    let mut rand = Rand::from(7);
    let n = rand.below(6) + 1;

    assert!(n >= 1 && n <= 6);
    assert!(rand.float() < 1.0);
}
```

`Rand::new()` begins somewhere else each time, and `Rand::from(seed)` gives the same numbers again.
`shuffle(&mut all)` puts a slice into any order. These numbers can be guessed: for a key or a
password, use `rand::secret(&mut bytes)`.

## Errors

A `std::sys::Error` prints as the system says it, such as `No such file or directory`. `code()` is
its number, which differs between systems, and `Error::MISSING`, `DENIED`, `EXISTS` and `INVALID`
are the usual ones. `INVALID` also stands for a text that is not UTF-8, or one with a zero in it.
On Windows, a reason that C has no number for has that of Windows below zero.

## Systems

| System                    | What is there                                                  |
| ------------------------- | -------------------------------------------------------------- |
| Linux                     | all, tested on x86-64 and x86                                  |
| Windows                   | all, tested on x86-64 under Wine                               |
| WebAssembly with WASI     | all but `proc`, tested on 32 bits                              |
| macOS, BSD, Solaris, etc. | compiles, not tested                                           |
| Android                   | compiles, not tested; `info`, `copy` and `dir` need version 11 |

Next: [The network](net.md).
