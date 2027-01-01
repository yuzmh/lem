# Settings of the machine

`-s KEY=VALUE` changes a setting, and can be given several times. The same keys go into the
sections of profiles and targets in [`cask.melo`](cask.md). `-s list` shows them.

## Processor and system

| Key               | Values                   | Meaning                                     |
| ----------------- | ------------------------ | ------------------------------------------- |
| `cpu`             | see `-a list`            | the processor, as `-a`                      |
| `with`, `without` | see `-i list`            | features, as `-i` and `-u`                  |
| `tune`            | see `-a list`            | the processor that the order of code is for |
| `abi`             | such as `lp64d`, `elfv2` | how functions of C call one another         |
| `float`           | `hard soft`              | whether floats have their own registers     |
| `system`          | such as `14.0`           | the oldest version that it runs on          |
| `triple`          | a name of LLVM           | another vendor or version for LLVM          |

## Code

| Key       | Values                           | Meaning                                  |
| --------- | -------------------------------- | ---------------------------------------- |
| `code`    | `tiny small kernel medium large` | how far away code and data can be        |
| `reloc`   | `static pic`                     | whether the program can lie anywhere     |
| `vector`  | `none 128 256 512`               | the bits of the vectors that LLVM makes  |
| `fuse`    | `yes no`                         | whether `a * b + c` is rounded only once |
| `align`   | a power of 2 up to `256`         | where functions start                    |
| `guard`   | `none branch return full`        | jumps that the processor checks          |
| `canary`  | `none strong all`                | functions that watch their stack         |
| `frame`   | `none calls all`                 | functions that keep a frame pointer      |
| `redzone` | `yes no`                         | whether data can lie below the stack     |
| `unwind`  | `none sync async`                | tables to walk up the stack              |
| `llvm`    | options                          | anything else that LLVM knows            |

## Linker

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
  the checks. It covers code of Melo; the libraries need it, too.
- `icf=all` can give two functions one address. With `safe`, those whose address is used keep their
  own.
- `fuse=yes` lets LLVM join products and sums of floats where the processor has an instruction for
  both, as with `-a native`. Some programs are faster then, and others slower. The last digits can
  differ from one processor to another, and from what `const` computes. Without it, a program gives
  the same results everywhere.
- `redzone` is `no` for `none` and `code=kernel`, as an interrupt writes there.
- The last seven are for ELF, but `stack` is also for WebAssembly.
- `llvm` and `args` go to LLVM and LLD as they are, with spaces between them. Melo promises nothing
  about them, and an option of LLVM can break a program.

```sh
melo build -a x86-64-v4 -s vector=512 -s align=64
melo build -s guard=full -s canary=strong -s id=sha1
melo build -s "llvm=-inline-threshold=500 -unroll-count=4" -s "args=-z separate-code"
```

A kernel, for example:

```sh
melo build -x none/x86_64 -s code=kernel -s reloc=static -s script=kernel.ld -s entry=start
```

