# Profiles

On this page: how much work goes into a fast program, and how much into a fast build.

A profile says how much work goes into a fast program, and how much into a fast build. Each has a
folder of its own in `out/`:

| Flag     | What it does                         | For                                       |
| -------- | ------------------------------------ | ----------------------------------------- |
| `-o raw` | no optimization at all               | looking at the code as it was written     |
| `-o dev` | the passes of Melo, and none of LLVM | `run` and `test`, which use it by default |
| `-o min` | `Oz`                                 | small programs                            |
| `-o max` | `O3`                                 | `build`, which uses it by default         |

```sh
melo run              # dev
melo run -o max       # as fast as a build
melo build            # max, to out/max/
melo build -o min     # to out/min/
```

## What stays the same

The meaning of a program does not depend on the profile. Checks for overflows, indices and
[conditions](../tour/contracts.md) stay in all of them, and so does `assert!`. What the compiler
proves is proven in all of them, too: a function with `#[no_panic]` is fine in each profile or in
none.

If you want code that differs, use [`#[when(profile == "max")]`](../ref/when.md).

## The processor

A program runs on all processors of its kind, so it has no newer instructions. `-a` allows more. For
x86-64:

| Flag           | Runs on                                        |
| -------------- | ---------------------------------------------- |
| `-a x86-64`    | all with 64 bits. This is the default.         |
| `-a x86-64-v3` | those with AVX2, from about 2015 on            |
| `-a x86-64-v4` | those with AVX-512                             |
| `-a native`    | this one, and those that have all that it has. |

`melo build -a list` shows all others, such as `znver3` or `cortex-a72`. `-i` adds features and `-u`
removes some: [Processors and features](target.md#processors-and-features). A program with
instructions that a processor does not have is stopped by the system.

For the last bit of speed on this computer, use `melo build -a native -l full`.

## LTO

The compiler divides a program into units, and compiles them at the same time. _Link-time
optimization_ (LTO) then looks across them:

| Flag      | Meaning                                                                  |
| --------- | ------------------------------------------------------------------------ |
| `-l none` | each unit alone, with copies of small functions that it calls. The usual |
| `-l thin` | units take what they need from each other, still at the same time        |
| `-l full` | all units become one. The most thorough, and the slowest                 |

LLVM optimizes each unit twice with LTO, and the second time counts as `linker and LTO` in the
output of `-t`. Profiles default to `none`. Use `-l` or set `lto = thin` in a profile, as the
Melo compiler does in `max`. This setting only applies to the cask being built.

A program that is small enough for one part needs none, so Melo leaves it out there.

LTO is a part of Melo and LLVM, and needs no other linker. It works across casks, but not into
libraries of C.

## Change a profile

A section in `cask.melo` (see [its keys](../ref/cask.md#sections)) changes a profile for
a cask, and a flag changes it for one build:

```ini
profile = raw           # of run and test

[max]
cpu = x86-64-v3
```

```sh
melo build -l thin -g
```

Next: [Targets](target.md).
