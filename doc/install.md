# Install

Melo is built from its source. It is made for Linux with glibc or musl, macOS, FreeBSD, NetBSD,
OpenBSD and Windows with MinGW; see [what was tried](limits.md#the-tools).

## Requirements

| Needed for        | What                                                                  |
| ----------------- | --------------------------------------------------------------------- |
| building          | CMake 3.25, Ninja, re2c, and a compiler for C17 and C++20             |
| building          | LLVM 23 and LLD 23 with headers, and the headers of Z3 and libgit2    |
| programs          | the library for C of the system, with `Scrt1.o`; not its headers      |
| proofs            | the library of Z3, which is loaded when a condition needs it          |
| casks from Git    | the library `libgit2`, which is loaded when a cask needs it; optional |
| the tests         | Python 3                                                              |
| the documentation | MkDocs, as `doc/req.txt` says; optional                               |

| System               | Packages                                                   |
| -------------------- | ---------------------------------------------------------- |
| Arch Linux           | `cmake ninja re2c gcc llvm lld z3 libgit2 python`          |
| Debian, Ubuntu       | `cmake ninja-build re2c g++ libz3-dev libgit2-dev python3` |
| macOS, with Homebrew | `llvm lld z3 re2c cmake ninja libgit2`                     |
| FreeBSD              | `cmake ninja re2c llvm23 z3 libgit2 python3`               |
| Windows, MSYS2       | see below                                                  |

On Debian and Ubuntu, `llvm-23-dev` and `liblld-23-dev` come from apt.llvm.org.

On macOS, the command line tools of Xcode have the SDK that programs are linked with, and CMake has
to be told where Homebrew keeps its packages:

```sh
cmake --preset release -DCMAKE_PREFIX_PATH="$(brew --prefix llvm);$(brew --prefix lld);$(brew --prefix z3);$(brew --prefix libgit2)"
```

On Windows, install [MSYS2](https://www.msys2.org), open its UCRT64 shell and install:

```sh
pacman -S --needed mingw-w64-ucrt-x86_64-{toolchain,cmake,ninja,llvm,lld,z3,libgit2,python} re2c
```

Programs are linked with the libraries of this toolchain. `melo` looks for them where the variable
`MSYSTEM_PREFIX` says, then around its own folder, and then in `C:/msys64/ucrt64`. Its DLLs, such as
those of LLVM and Z3, have to be in `PATH` or beside `melo.exe`.

## Build

This configures, builds and tests everything:

```sh
cmake --workflow --preset release
```

The command is `build/melo` then. To only build it:

```sh
cmake --preset release
cmake --build build
```

`melo` loads the library `libmelogen.so`, or `libmelogen.dll` on Windows, when it has to make
machine code. It looks for it in its own folder first, and in `../lib` after that. The
[standard casks](cask/owncore.md#where-the-casks-are) are in the folder `std` of the source, or in
`../share/melo/std`. Beside `std` is the folder `mlib`, where the build has prepared them for each
[profile](tool/prof.md). Without it, the first build of each cask takes 45 ms longer. So all of them
belong together if you copy them.

To have it in the system:

```sh
sudo cmake --install build
```

Check the installation:

```sh
melo new hello
cd hello
melo run
```

Next: [your first program](start.md).

## Settings of the build

| Setting                        | Default   | Meaning                                         |
| ------------------------------ | --------- | ----------------------------------------------- |
| `--preset debug`               | `release` | checks of memory and behavior, in `build/debug` |
| `-DLLVM_DIR=/path`             |           | the folder with `LLVMConfig.cmake` of LLVM 23   |
| `-DCMAKE_CXX_COMPILER=clang++` |           | another compiler                                |
| `-DCMAKE_INSTALL_PREFIX=/path` |           | where to install                                |

`cmake --build build -t fast` makes a second `melo` in `build/fast`, which GCC orders by what runs
of the compiler have shown. It checks programs about 10 % faster. Install it with `cmake --install
build/fast`.

With `-DMELO_EMIT=OFF` there is no part for LLVM, and LLVM is not needed. Such a `melo` only looks
for errors. This also builds it for another system, here for Windows on Linux, where `FOLDER` has
copies of `z3.h` and `git2.h`:

```sh
cmake -S . -B build/windows -G Ninja -DCMAKE_BUILD_TYPE=Release -DMELO_EMIT=OFF \
  -DCMAKE_SYSTEM_NAME=Windows -DCMAKE_C_COMPILER=x86_64-w64-mingw32-gcc \
  -DCMAKE_CXX_COMPILER=x86_64-w64-mingw32-g++ -DCMAKE_CROSSCOMPILING_EMULATOR=wine \
  -DMELO_Z3_INCLUDE=FOLDER -DCMAKE_C_FLAGS="-idirafter FOLDER"
```

Other targets are `bench`, `format` and `check-format`. The file `CONTRIBUTING.md` of the source has
all of them.

## What a program needs

A program only needs the library for C, and the libraries that it names with
[`link`](tool/cask.md#libraries-of-c). It does not need LLVM, Z3 or anything else of Melo.

## Files that Melo writes

Melo writes to the folder of the cask: programs and the [cache](tool/cache.md) go to `out/`, which
can be deleted at any time. Standard casks from the net go to `~/.melo`.
