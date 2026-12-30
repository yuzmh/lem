# Targets

`lem` builds for the computer that it runs on. `-x` chooses another one:

```sh
lem build -x aarch64-linux-gnu
lem build -x x86_64-windows-gnu
lem build -x thumbv7em-none -b:lib
```

The result is in `out/TARGET/PROFILE/`. `lem targets` lists all names.

## Names

A name is `PROCESSOR-SYSTEM`, or `PROCESSOR-SYSTEM-ABI` where a system has several libraries for C:

| Part      | Values                                                                          |
| --------- | ------------------------------------------------------------------------------- |
| processor | `x86_64 x86 aarch64 aarch64_be arm thumbv6m thumbv7m thumbv7em thumbv8m`        |
|           | `riscv64 riscv32 loongarch64 powerpc64le powerpc64 powerpc s390x sparc64`       |
|           | `mips64el mips64 mipsel mips wasm32 wasm64`                                     |
| system    | `linux windows macos ios freebsd netbsd openbsd wasi`, and `none` for no system |
| ABI       | `gnu musl android` for Linux, and `gnu msvc` for Windows                        |

A name with an instruction set behind the processor, such as those of other compilers, is an error
that tells the closest one of LEM.

## What it takes

LEM has the code generators of all processors and the linkers of all systems in it. Only the library
for C of the target is not: `-r` names the folder that has it, as in `/usr/aarch64-linux-gnu`.

| Target              | What is needed for a program                                                                                        |
| ------------------- | ------------------------------------------------------------------------------------------------------------------- |
| Linux, BSD, Android | a folder with its library for C                                                                                     |
| `windows-gnu`       | the libraries of MinGW-w64                                                                                          |
| `windows-msvc`      | the libraries of Visual Studio, which LEM does not link with: build `-b:obj` or `-b:lib`                            |
| macOS, iOS          | the SDK of Apple                                                                                                    |
| `none`              | nothing. The program has to say [where memory comes from](../language/alloc.md#your-own-allocator) if it needs any. |
| `wasm32-none`       | nothing. Functions with `#[export]` are what others see.                                                            |

`-b:obj` and `-b:lib` never need a folder.

`lem run` and `lem test` start programs of another target with what `-e` names:

```sh
lem test -x riscv64-linux-gnu -r /usr/riscv64-linux-gnu -e qemu-riscv64
```

## Settings

A section in `cask.lem` saves the flags. `target` is the one to build for without `-x`:

```text
target = aarch64-linux-gnu

[target aarch64-linux-gnu]
cpu = cortex-a72
root = /usr/aarch64-linux-gnu
run = qemu-aarch64
```

## In the source

[`#[when(...)]`](../language/attributes.md#when) chooses code by `os`, `arch`, `abi`, `word`,
`unix`, `libc`, `little` and `big`:

```rust
#[when(word == "64")]
const BITS: usize = 64;

#[when(word == "32")]
const BITS: usize = 32;

#[test]
fn words() {
    assert!(size_of::<usize>() * 8 == BITS);
}
```

`#[repr(c)]`, `extern "C"` and `#[export]` follow the rules for C of each target.

## What is tested

The tests of LEM run on x86-64, and in emulators for all processors with Linux except wasm64.
Objects are built for each target. Programs for `x86_64-windows-gnu` and `wasm32-none` are run, too.
Programs for macOS, iOS, Android, BSD, WASI and real microcontrollers have not been tested yet.
