# Install

Melo is built from its source. It is made for Linux with glibc or musl, macOS, FreeBSD, NetBSD,
OpenBSD and Windows with MinGW; see [what was tried](limits.md#the-tools).

## Requirements

| Needed for        | What                                                                  |
| ----------------- | --------------------------------------------------------------------- |
| building          | a shell, GNU make, `curl`, and a compiler for C and C++20             |
| building          | LLVM 23 and LLD 23 with headers, and Z3 and libgit2                   |
| programs          | the library for C of the system, with `Scrt1.o`; not its headers      |
| proofs            | the library of Z3, which is loaded when a condition needs it          |
| casks from Git    | the library `libgit2`, which is loaded when a cask needs it; optional |
| the documentation | MkDocs, as `doc/req.txt` says; optional                               |

| System               | Packages                         |
| -------------------- | -------------------------------- |
| Arch Linux           | `gcc make llvm lld z3 libgit2`   |
| Debian, Ubuntu       | `g++ make libz3-dev libgit2-dev` |
| macOS, with Homebrew | `llvm lld z3 libgit2`            |
| FreeBSD              | `gmake llvm23 z3 libgit2`        |
| Windows, MSYS2       | see below                        |

On Debian and Ubuntu, `llvm-23-dev` and `liblld-23-dev` come from apt.llvm.org.

On Windows, install [MSYS2](https://www.msys2.org), open its UCRT64 shell and install:

```sh
pacman -S --needed mingw-w64-ucrt-x86_64-{toolchain,llvm,lld,z3,libgit2} make
```

Programs are linked with the libraries of this toolchain. `melo` looks for them where the variable
`MSYSTEM_PREFIX` says, then around its own folder, and then in `C:/msys64/ucrt64`. Its DLLs, such as
those of LLVM and Z3, have to be in `PATH` or beside `melo.exe`.

## Build

This makes the compiler, `out/max/melo`, in about half a minute:

```sh
make -j
```

The compiler is written in Melo. So `make` first gets one that Melo wrote as a file in C, for
your system, and compares it with the sum in `boot.sum`. This one builds the compiler, which then
builds itself. The final compiler uses ThinLTO in its `max` profile. Later changes only need
`out/max/melo build -k melo`. To skip ThinLTO for a quicker rebuild, add `-l none`.

Without a network, put the file `melo-SYSTEM.c.gz` of the release `boot` into `out/boot/`, or name a
`melo` of the same version in the variable `MELO`.

Variables say what is not at its usual place:

| Variable      | Default       | Meaning                                       |
| ------------- | ------------- | --------------------------------------------- |
| `CC`, `CXX`   | `cc`, `c++`   | the compilers for C and C++                   |
| `LLVM_CONFIG` | `llvm-config` | the program of LLVM 23 that knows where it is |
| `LLD`         |               | the folder with `lib` and `include` of LLD    |
| `MELO`        |               | a compiler that builds this one               |

On FreeBSD, GNU make is the package `gmake`, and `LLVM_CONFIG` is
`/usr/local/llvm23/bin/llvm-config`. On macOS, the command line tools of Xcode have the SDK that
programs are linked with, and Homebrew keeps its packages apart:

```sh
LLVM_CONFIG="$(brew --prefix llvm)/bin/llvm-config" LLD="$(brew --prefix lld)" make -j
```

To have it in the system, in `/usr/local` or the folder that `PREFIX=` names:

```sh
sudo make install
```

`melo` loads the library `libmelogen.so`, or `libmelogen.dll` on Windows, when it has to make
machine code. It looks for it in its own folder first, and in `../lib` after that. The
[standard casks](cask/owncore.md#where-the-casks-are) are in the folder `std` of the source, or in
`../share/melo/std`. So all of them belong together if you copy them.

Check the installation:

```sh
melo new hello
cd hello
melo run
```

Next: [your first program](start.md).

## What a program needs

A program only needs the library for C, and the libraries that it names with
[`link`](tool/cask.md#libraries-of-c). It does not need LLVM, Z3 or anything else of Melo.

## Files that Melo writes

Melo writes to the folder of the cask: programs and the [cache](tool/cache.md) go to `out/`, which
can be deleted at any time. Standard casks from the net go to `~/.melo`.
