# Targets

On this page: building for another system or processor.

`melo` builds for the computer that it runs on. `-x` chooses another one:

```sh
melo build -x linux/aarch64
melo build -x windows/x86_64
melo build -x none/thumb -a cortex-m4 -b lib
```

The result is in `out/PROFILE/TARGET/`, such as `out/max/linux-aarch64-gnu/`.

## Names

A name is `SYSTEM/PROCESSOR-ABI`. The ABI is how functions call one another, and which library for C
there is. Without it, the first one in this table is taken:

| Systems                                                                         | ABI                               |
| ------------------------------------------------------------------------------- | --------------------------------- |
| `linux`                                                                         | `gnu musl android ohos`           |
| - with floats in software, on ARM, MIPS and LoongArch                           | `gnusf muslsf`                    |
| - with addresses of 32 bits on processors of 64                                 | `gnux32 muslx32 gnun32 musln32`   |
|                                                                                 | `gnuilp32`                        |
| `windows`                                                                       | `gnu msvc cygwin`                 |
| `ios tvos watchos visionos`                                                     | none for the device, `sim macabi` |
| `macos driverkit freebsd netbsd openbsd dragonfly solaris aix zos`              | none                              |
| `haiku fuchsia serenity hermit rtems cheriot qurt ps4 ps5 uefi wasi emscripten` | none                              |
| `hurd`                                                                          | `gnu`                             |
| `managarm`                                                                      | `mlibc`                           |
| `liteos`                                                                        | `ohos`                            |
| `none`: no system at all, for kernels and microcontrollers                      | none, `ilp32` for `aarch64`       |

The processors are all those of LLVM that are not for graphics:

| Family     | Names                                                             |
| ---------- | ----------------------------------------------------------------- |
| x86        | `x86_64 x86`                                                      |
| ARM        | `aarch64 aarch64_be aarch64_32 arm armeb thumb thumbeb`           |
| RISC-V     | `riscv64 riscv32 riscv64be riscv32be`                             |
| others     | `loongarch64 loongarch32 powerpc64le powerpc64 powerpcle powerpc` |
|            | `mips64el mips64 mipsel mips s390x sparc64 sparc sparcel m68k`    |
|            | `hexagon csky arc xtensa ve`                                      |
| for `none` | `avr msp430 bpf bpfeb lanai xcore`                                |
| virtual    | `wasm32 wasm64`                                                   |

`melo build -x list` shows all names that fit together. LLVM is often built without `arc`, `csky`,
`m68k` and `xtensa`, and then `melo` says so.

## Processors and features

The name of a target never says which instructions a processor has. Two flags choose them, and a
third one removes some:

```sh
melo build -a x86-64-v3 -i aes,sha        # this processor, and these too
melo build -a native -u avx512f           # this computer, without these
melo build -x linux/riscv64 -i v,zba,zbb
```

Two commands list what LLVM knows. The features that are used have a `*`:

```sh
melo build -x linux/aarch64 -a list
melo build -x linux/aarch64 -a cortex-a72 -i list
```

## Other settings

`-s KEY=VALUE` changes anything else about the processor, the code and the linker, such as
`-s canary=strong` or `-s stack=1048576`. They are listed in the
[reference](../ref/machine.md). `-s list` shows them too.

## What it takes

Melo has the code generators of all processors and the linkers of all systems in it. Only the
library for C of the target is not: `-r` names the folder that has it, as in
`/usr/aarch64-linux-gnu`.

| Target              | What is needed for a program                                                              |
| ------------------- | ----------------------------------------------------------------------------------------- |
| Linux, BSD, Android | a folder with its library for C                                                           |
| `windows/*-gnu`     | the libraries of MinGW-w64                                                                |
| `windows/*-msvc`    | the libraries of Visual Studio, which Melo does not link with: build `-b obj` or `-b lib` |
| the ones of Apple   | the SDK                                                                                   |
| `none`              | nothing, but see below for small processors                                               |

`-b obj` and `-b lib` never need a folder. They are what other systems need for now: Melo makes
object files for all of them, but only knows how to link programs for Linux, Windows with MinGW,
Apple, BSD, WASI and `none`. `none/xcore` only has `-b asm`.

Some small processors cannot divide, or multiply numbers of 64 bits. LLVM calls functions for that,
which are in `libclang_rt.builtins.a` or `libgcc.a` of their toolchain. Melo finds the first one in
the folder of `-r`, and `link` in `cask.melo` can name either.

`melo run` and `melo test` start programs of another target with what `-e` names:

```sh
melo test -x linux/riscv64 -r /usr/riscv64-linux-gnu -e qemu-riscv64
```

## In cask.melo

A section saves the flags of a target. It has `root`, `run`, and all settings of the machine.
`target` is the one to build for without `-x`:

```ini
[build]
target = linux/aarch64

[target linux/aarch64]
cpu = cortex-a72
with = crc,aes
root = /usr/aarch64-linux-gnu
run = qemu-aarch64
```

## In the source

[`#[when(...)]`](../ref/when.md) chooses code by `os`, `arch`, `abi`, `word`, `unix`, `apple`,
`libc`, `little`, `big` and `has(feature)`:

```rust
#[when(word == "64")]
const BITS: usize = 64;

#[when(word == "32")]
const BITS: usize = 32;

#[when(word == "16")]
const BITS: usize = 16;

#[test]
fn words() {
    assert!(__size::<usize>() * 8 == BITS);
}
```

`#[repr(c)]`, `extern "C"` and `#[expose]` follow the rules for C of each target.

## What is tested

The tests of Melo run on x86-64, and in emulators for 17 processors with Linux. Object files are
built for each target. Programs for `windows/x86_64-gnu` and `none/wasm32` are run, too. Programs
for Apple, Android, BSD, WASI and real microcontrollers have not been tested yet.

Next: [Tests](test.md).
