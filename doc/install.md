# Install

LEM runs on Linux, and is built from its source.

## Requirements

| Needed for        | What                                                                              |
| ----------------- | --------------------------------------------------------------------------------- |
| building          | CMake 3.25, Ninja, re2c, and a compiler for C17 and C++20                         |
| building          | LLVM 23 and LLD 23, with headers and libraries, and the headers of Z3 and libgit2 |
| programs          | the library for C of the system: its headers are not needed, but `Scrt1.o` is     |
| proofs            | the library of Z3, which is loaded when a condition needs it                      |
| casks from Git    | the library `libgit2`, which is loaded when a cask needs it; optional             |
| the tests         | Python 3                                                                          |
| the documentation | MkDocs, as `doc/req.txt` says; optional                                           |

| System         | Packages                                                                                                       |
| -------------- | -------------------------------------------------------------------------------------------------------------- |
| Arch Linux     | `cmake ninja re2c gcc llvm lld z3 libgit2 python`                                                              |
| Debian, Ubuntu | from apt.llvm.org: `llvm-23-dev liblld-23-dev`, and `cmake ninja-build re2c g++ libz3-dev libgit2-dev python3` |

## Build

This configures, builds and tests everything:

```sh
cmake --workflow --preset release
```

The command is `build/lem` then. To only build it:

```sh
cmake --preset release
cmake --build build
```

`lem` loads the library `liblemgen.so` when it has to make machine code. It looks for it in its own
folder first, and in `../lib` after that. The [standard casks](lang/core.md#where-it-is) are in the
folder `std` of the source, or in `../share/lem/std`. So all of them belong together if you copy
them.

To have it in the system:

```sh
sudo cmake --install build
```

Check the installation:

```sh
lem new hello
cd hello
lem run
```

The [quick start](start.md) goes on from here.

## Settings of the build

| Setting                        | Default   | Meaning                                                   |
| ------------------------------ | --------- | --------------------------------------------------------- |
| `--preset debug`               | `release` | checks of memory and undefined behavior, in `build/debug` |
| `-DLLVM_DIR=/path`             |           | the folder with `LLVMConfig.cmake` of LLVM 23             |
| `-DCMAKE_CXX_COMPILER=clang++` |           | another compiler                                          |
| `-DCMAKE_INSTALL_PREFIX=/path` |           | where to install                                          |

`cmake --build build -t fast` makes a second `lem` in `build/fast`, which GCC orders by what runs of
the compiler have shown. It checks programs about 10 % faster. Install it with
`cmake --install build/fast`.

Other targets are `bench`, `format` and `check-format`. The file `CONTRIBUTING.md` of the source has
all of them.

## What a program needs

A program only needs the library for C, and the libraries that it names with
[`link`](tool/cask.md#libraries). It does not need LLVM, Z3 or anything else of LEM.

## Files that LEM writes

LEM writes to the folder of the cask: programs to `out/`, and the [cache](tool/cache.md) to `.lem/`.
Both can be deleted at any time. Standard casks from the net go to `~/.lemlang`.
