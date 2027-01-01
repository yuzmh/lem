# Programs

Run other programs, connect them by pipes, and end this one. `std::proc` has these functions.

```rust
use std::proc::Cmd;

fn main() -> Result<(), std::Error> {
    let code = Cmd::new("true").run()?;

    println!("it ended with {code}");
    Ok(())
}
```

```text
it ended with 0
```

## Cmd

A `Cmd` is a program with its arguments. They go to it as they are, without a shell, so a space
or a `$` has no meaning.

| Function           | What it does                                   |
| ------------------ | ---------------------------------------------- |
| `Cmd::new(name)`   | a program, looked for in the folders of `PATH` |
| `arg(word)`        | adds an argument                               |
| `dir(path)`        | the folder that it runs in                     |
| `env(name, value)` | a variable for it                              |
| `input(bytes)`     | what it reads, in place of the input           |
| `errors()`         | `output` also has what it says of errors       |
| `run()`            | waits for it, and returns its code             |
| `output()`         | the same, with what it wrote: an `Output`      |
| `start()`          | a `Child` that runs beside this program        |
| `become()`         | it runs in place of this program               |

All three that start it fail with `MISSING` if there is no such program. An `Output` has `code` and
`bytes`; what goes to the output for errors stays on that of this program.

```rust
use alloc::Str;
use std::proc::Cmd;

fn main() -> Result<(), std::Error> {
    let said = Cmd::new("sort").input("b\na\n".bytes()).output()?;

    print!("{}", Str::lossy(&said.bytes));
    Ok(())
}
```

```text
a
b
```

## Pipelines

`pipeline` runs programs side by side, each reading what the one before writes, as `a | b` does in
a shell. The `input` of the first one is read; those of the others are not. The result is the
output and the code of the last one. All of them are waited for.

```rust
use alloc::Str;
use std::proc::{self, Cmd};

fn main() -> Result<(), std::Error> {
    let all = [
        Cmd::new("sort").input("b\nc\na\n".bytes()),
        Cmd::new("tr").arg("a-z").arg("A-Z"),
    ];

    print!("{}", Str::lossy(&proc::pipeline(&all)?.bytes));
    Ok(())
}
```

```text
A
B
C
```

## Child

| Function | What it does                     |
| -------- | -------------------------------- |
| `id()`   | the number that the system has   |
| `wait()` | waits for it, and gives its code |
| `kill()` | ends it at once                  |

A `Child` that is dropped goes on by itself and leaves nothing behind when it ends.

## This program

| Function           | What it does                                 |
| ------------------ | -------------------------------------------- |
| `proc::exit(code)` | ends the program at once; nothing is dropped |
| `proc::id()`       | the number that the system has for it        |

Return from `main` to end with all values dropped. `exit` is for where that is not possible; call
`flush` on what keeps data first.

## Systems

On systems like Unix, a program that a signal ends has a code above 128, as in a shell. On Windows,
the arguments are joined into one line as programs of C read it back, and batch files are refused,
since a shell would read them again. WebAssembly has no other programs: there is only `exit`, and a
program that names `Cmd` does not compile.

Next: [Environment](env.md).
