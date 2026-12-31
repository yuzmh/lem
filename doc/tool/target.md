# Targets

`lem` builds for the computer that it runs on. `-x` chooses another one:

```sh
lem build -x linux/aarch64
lem build -x windows/x86_64
lem build -x none/thumb -a cortex-m4 -b lib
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
| `none`: no system at all, for kernels and microcontrollers                      | none                              |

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

`lem build -x list` shows all names that fit together. LLVM is often built without `arc`, `csky`,
`m68k` and `xtensa`, and then `lem` says so.

## Processors and features

The name of a target never says which instructions a processor has. Two flags choose them, and a
third one removes some:

```sh
lem build -a x86-64-v3 -i aes,sha        # this processor, and these too
lem build -a native -u avx512f           # this computer, without these
lem build -x linux/riscv64 -i v,zba,zbb
```

Two commands list what LLVM knows. The features that are used have a `*`:

```sh
lem build -x linux/aarch64 -a list
lem build -x linux/aarch64 -a cortex-a72 -i list
```

## Settings of the machine

`-s KEY=VALUE` sets anything else, and can be there several times:

The processor and the system:

| Key               | Values                   | Meaning                                     |
| ----------------- | ------------------------ | ------------------------------------------- |
| `cpu`             | see `-a list`            | the processor, as `-a`                      |
| `with`, `without` | see `-i list`            | features, as `-i` and `-u`                  |
| `tune`            | see `-a list`            | the processor that the order of code is for |
| `abi`             | such as `lp64d`, `elfv2` | how functions of C call one another         |
| `float`           | `hard soft`              | whether floats have their own registers     |
| `system`          | such as `14.0`           | the oldest version that it runs on          |
| `triple`          | a name of LLVM           | another vendor or version for LLVM          |

The code:

| Key       | Values                           | Meaning                                 |
| --------- | -------------------------------- | --------------------------------------- |
| `code`    | `tiny small kernel medium large` | how far away code and data can be       |
| `reloc`   | `static pic`                     | whether the program can lie anywhere    |
| `vector`  | `none 128 256 512`               | the bits of the vectors that LLVM makes |
| `align`   | a power of 2 up to `256`         | where functions start                   |
| `guard`   | `none branch return full`        | jumps that the processor checks         |
| `canary`  | `none strong all`                | functions that watch their stack        |
| `frame`   | `none calls all`                 | functions that keep a frame pointer     |
| `redzone` | `yes no`                         | whether data can lie below the stack    |
| `unwind`  | `none sync async`                | tables to walk up the stack             |
| `llvm`    | options                          | anything else that LLVM knows           |

The linker:

| Key      | Values                | Meaning                                    |
| -------- | --------------------- | ------------------------------------------ |
| `icf`    | `none safe all`       | which functions with the same code are one |
| `gc`     | `yes no`              | whether what nobody uses is left out       |
| `strip`  | `none debug all`      | which names are left out                   |
| `args`   | arguments             | anything else that LLD knows               |
| `stack`  | a number of bytes     | the size of the stack                      |
| `script` | a file                | a script                                   |
| `entry`  | a function            | what the system starts                     |
| `loader` | a path                | what loads the program and its libraries   |
| `bind`   | `lazy now`            | when functions of libraries are found      |
| `id`     | `none fast sha1 uuid` | a number that names the build              |
| `soname` | a name                | what programs call this library            |
| `rpath`  | a folder              | where the program looks for libraries      |

- `guard` uses CET on x86, and BTI and PAC on AArch64. Older processors run the same program without
  the checks. It covers code of LEM; the libraries need it, too.
- `icf=all` can give two functions one address. With `safe`, those whose address is used keep their
  own.
- `redzone` is `no` for `none` and `code=kernel`, as an interrupt writes there.
- The last seven are for ELF, but `stack` is also for WebAssembly.
- `llvm` and `args` go to LLVM and LLD as they are, with spaces between them. LEM promises nothing
  about them, and an option of LLVM can break a program.

```sh
lem build -a x86-64-v4 -s vector=512 -s align=64
lem build -s guard=full -s canary=strong -s id=sha1
lem build -s "llvm=-inline-threshold=500 -unroll-count=4" -s "args=-z separate-code"
```

A kernel, for example:

```sh
lem build -x none/x86_64 -s code=kernel -s reloc=static -s script=kernel.ld -s entry=start
```

## What it takes

LEM has the code generators of all processors and the linkers of all systems in it. Only the library
for C of the target is not: `-r` names the folder that has it, as in `/usr/aarch64-linux-gnu`.

| Target              | What is needed for a program                                                             |
| ------------------- | ---------------------------------------------------------------------------------------- |
| Linux, BSD, Android | a folder with its library for C                                                          |
| `windows/*-gnu`     | the libraries of MinGW-w64                                                               |
| `windows/*-msvc`    | the libraries of Visual Studio, which LEM does not link with: build `-b obj` or `-b lib` |
| the ones of Apple   | the SDK                                                                                  |
| `none`              | nothing, but see below for small processors                                              |

`-b obj` and `-b lib` never need a folder. They are what other systems need for now: LEM makes
object files for all of them, but only knows how to link programs for Linux, Windows with MinGW,
Apple, BSD, WASI and `none`. `none/xcore` only has `-b asm`.

Some small processors cannot divide, or multiply numbers of 64 bits. LLVM calls functions for that,
which are in `libclang_rt.builtins.a` or `libgcc.a` of their toolchain. LEM finds the first one in
the folder of `-r`, and `link` in `cask.lem` can name either.

`lem run` and `lem test` start programs of another target with what `-e` names:

```sh
lem test -x linux/riscv64 -r /usr/riscv64-linux-gnu -e qemu-riscv64
```

## In cask.lem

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

[`#[when(...)]`](../lang/attr.md#when) chooses code by `os`, `arch`, `abi`, `word`, `unix`, `apple`,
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
    assert!(size_of::<usize>() * 8 == BITS);
}
```

`#[repr(c)]`, `extern "C"` and `#[expose]` follow the rules for C of each target.

## What is tested

The tests of LEM run on x86-64, and in emulators for 17 processors with Linux. Object files are
built for each target. Programs for `windows/x86_64-gnu` and `none/wasm32` are run, too. Programs
for Apple, Android, BSD, WASI and real microcontrollers have not been tested yet.
