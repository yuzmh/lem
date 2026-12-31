# What LEM does not do yet

This page lists what you will miss, so that you can decide before you write much code. LEM is at
version 0.1.0, the first one. What it can do is shown in the [tour](tour/index.md).

## The language

- **It may still change.** Before 1.0, a new version may stop accepting an old program, and there is
  no switch that keeps the old meaning.
- **No lifetimes to write means a price.** What the result of a function borrows follows from its
  body, so a change there can break its callers. A call through a function value or a trait object
  may borrow from all parameters. See [What functions return](tour/returns.md#the-price).
- **No `async` or `await`.** [Tasks](tour/tasks.md) are generators, and there is no executor.
- **No unions.** An `enum` or [`__bits`](ref/native.md) does most of what they are used for.
- **A macro sees trees, not types.** See [what macros cannot
  do](tour/macros.md#what-macros-cannot-do).

## The casks

The [standard casks](cask/index.md) are small. There is nothing for:

- threads that go on by themselves, and channels of a fixed size;
- sockets on WASI, encryption, and HTTP;
- time zones;
- formats other than JSON.

Take these from C; see [Calling C](tour/ffi.md). Such code needs `#[unsafe(ffi)]`. `std` is for
systems like Unix, Windows and WASI. [The system](cask/sys.md#systems)
lists what is tested. There is no `extern "system"`, so on Windows on x86 with 32 bits,
a program that uses files, folders, the environment or other programs does not link.

## The tools

- **The compiler is only tried well on Linux** on x86-64, with glibc. Its part for Windows without
  LLVM was tried with wine, and the builds for macOS, FreeBSD and Windows are only checked by the
  jobs of CI. Those for musl, NetBSD and OpenBSD were not tried. It builds programs for [many
  systems](tool/target.md), and not all of them have been tested.
- **A Mac with an ARM processor** cannot compute with `f80` or `f128` in constants and macros, as
  its compiler for C has no such floats. Constants of a target of 32 bits that take memory fail
  there, as the system gives none below 4 GB.
- **OpenBSD** limits the memory of a process, and `lem` asks for much of it at once. Raise the
  limit with `ulimit -d` if it says that there are no addresses for a table.
- **No registry of casks.** A dependency is a folder or a Git repository.
- **No formatter, no language server, no generator of documentation.**
- **One error for each function** at a time.
- **Debuggers do not know LEM.** They read it as Rust; see [Debugging](tool/debug.md).

## Fixed limits

| What                                   | Limit      |
| -------------------------------------- | ---------- |
| parameters of a function               | 60         |
| parameters in `<>`                     | 64         |
| levels of nesting                      | 256        |
| macros that call one another           | 64 levels  |
| size of a type                         | 2 GB       |
| size of all source                     | 4 GB       |
| steps of one run in the compiler       | 50 million |
| memory of one run in the compiler      | 64 MB      |
| calls inside one another in a constant | 1000       |

Ideas and reports of mistakes are welcome where the source of LEM is.
