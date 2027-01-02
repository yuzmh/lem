# What Melo does not do yet

This page lists what you will miss, so that you can decide before you write much code. Melo is at
version 0.1.0, the first one. What it can do is shown in the [tour](tour/index.md).

## The language

- **It may still change.** Before 1.0, a new version may stop accepting an old program, and there is
  no switch that keeps the old meaning.
- **Inferred borrows can change.** Without [`#[borrow(a, b)]`](tour/returns.md#declared-sources),
  changing a body can break callers. An unknown function value or a trait object can still borrow
  from all parameters.
- **No `async` or `await`.** [Tasks](tour/tasks.md) are generators, and there is no executor.
- **No unions.** An `enum` or [`__bits`](ref/native.md) does most of what they are used for.
- **A macro sees trees, not types.** See [what macros cannot
  do](tour/macros.md#what-macros-cannot-do).

## The casks

The [standard casks](cask/index.md) are small. There is nothing for:

- threads that go on by themselves (for bounded channels see [Sharing](cask/sync.md#channel)),
- sockets on WASI, encryption, and HTTP;
- named time zones and daylight saving rules,
- structured text formats beyond JSON and [CSV](cask/csv.md).

Take these from C; see [Calling C](tour/ffi.md). Such code needs `unsafe`. `std` is for
systems like Unix, Windows and WASI. [os](cask/os.md#systems) lists what
is tested. There is no `extern "system"`, so on Windows on x86 with 32 bits,
a program that uses files, folders, the environment or other programs does not link.

## The tools

- **The compiler is tested** on Linux with glibc, macOS on ARM, Windows with MinGW and FreeBSD, for
  each change. It is made for musl, NetBSD and OpenBSD too, but was never tried there. It builds
  programs for [many systems](tool/target.md), and not all of them have been tested.
- **A Mac with an ARM processor** cannot compute with `f80` or `f128` in constants and macros, as
  its compiler for C has no such floats.
- **On Windows**, an index out of bounds is reported without its value and the length.
- **OpenBSD** limits the memory of a process, and `melo` asks for much of it at once. Raise the
  limit with `ulimit -d` if it says that there are no addresses for a table.
- **No registry of casks.** A dependency is a folder or a Git repository.
- **[Generated documentation](tool/index.md)** lists public items without links between them.
- **The [language server](tool/editor.md)** completes names, paths and members. It still
  checks the whole cask on edits and offers imports only from the same cask.
- **Debuggers do not know Melo.** They read it as Rust; see [Debugging](tool/debug.md).

## Fixed limits

| What                              | Limit      |
| --------------------------------- | ---------- |
| parameters of a function          | 60         |
| parameters in `<>`                | 64         |
| levels of nesting                 | 256        |
| macros that call one another      | 64 levels  |
| size of a type                    | 2 GB       |
| size of all source                | 4 GB       |
| steps of one run in the compiler  | 50 million |
| memory of one run in the compiler | 64 MB      |

Ideas and reports of mistakes are welcome where the source of Melo is.
