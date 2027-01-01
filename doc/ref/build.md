# build.me

A cask can have a program `build.me` beside its `cask.melo`. It runs before the cask is built, to
make sources, compile a library of C, or look for what the system has.

```melo
use alloc::fmt;
use std::{env, file, path, proc::Cmd};

fn main() -> Result<(), std::Error> {
    let to = env::var("MELO_OUT").get();
    let words = file::text("data/words")?;
    let code = fmt!("pub const COUNT: usize = ", words.lines().count(), ";\n");

    file::write(&path::join(&to, "words.me"), code.bytes())?;
    Cmd::new("make").arg("-C").arg("native").run()?;
    println!("link = native");
    println!("watch = data");
    Ok(())
}
```

It is an ordinary program for this computer, whatever the target of the build is. It has `core`,
`alloc`, `os` and `std`, and runs in the folder of its cask.

## What it makes

The sources that it writes to the folder in `MELO_OUT` are the module `made` of the cask:

```melo
use made::words::COUNT;
```

## What it prints

Lines in the form of [cask.melo](cask.md) are for the build. All others are for the user.

| Line                  | What it does                                                         |
| --------------------- | -------------------------------------------------------------------- |
| `link = z`            | links the library `z`, as `link` in `cask.melo`                      |
| `define = name=value` | a value for `#[when(name == "value")]` in the whole program, as `-d` |
| `watch = path`        | a file or a folder that it reads; without a change, it does not run  |

Without a `watch`, it runs again when any file of its cask has changed. It also does when
`build.me`, the target or the profile is another one. If it ends with another code
than 0, the build fails.

## What it knows

| Variable       | What it has                               |
| -------------- | ----------------------------------------- |
| `MELO_OUT`     | the folder for sources, which is empty    |
| `MELO_TARGET`  | the target, such as `linux/x86_64-gnu`    |
| `MELO_PROFILE` | the profile: `raw`, `dev`, `min` or `max` |

The casks that a cask needs can have a `build.me` too, and these run first. So whoever builds a
cask, or only checks it, runs programs of all casks that it needs.

Next: [Flags](flags.md).
