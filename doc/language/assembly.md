# Assembly

`asm!` puts instructions of the processor into a function. It needs the capability `asm`:

```rust
#[when(arch == "x86_64")]
fn ticks() -> u64 {
    let low: u32;
    let high: u32;

    #[unsafe(asm)]
    asm!("rdtsc", out("eax") low, out("edx") high);

    (high as u64) << 32 | low as u64
}

#[when(arch == "x86_64")]
#[test]
fn time() {
    let first = ticks();

    assert!(ticks() >= first);
}
```

The first argument is the text of the instructions. These can follow, in any order and number:

| Argument            | Meaning                                                              |
| ------------------- | -------------------------------------------------------------------- |
| `in("reg") x`       | the value `x` is in this register before                             |
| `out("reg") x`      | the variable `x` gets this register after. It needs no value before. |
| `inout("reg") x`    | both: the variable `x` goes in, and gets the result                  |
| `clobber("reg")`    | the instructions change this register                                |
| `clobber("memory")` | they read or write memory that is not an argument                    |

## Registers that the compiler chooses

`"any"` in place of a name leaves the choice to the compiler. `{0}` in the text is the register of
the first argument, `{1}` that of the second, and so on. This costs least, as no value has to move:

```rust
#[when(arch == "x86_64")]
fn sum(a: u64, b: u64) -> u64 {
    let mut c = a;

    #[unsafe(asm)]
    asm!("add {0}, {1}", inout("any") c, in("any") b);

    c
}

#[when(arch == "aarch64")]
fn sum(a: u64, b: u64) -> u64 {
    let c: u64;

    #[unsafe(asm)]
    asm!("add {0}, {1}, {2}", out("any") c, in("any") a, in("any") b);

    c
}

#[when(arch == "x86_64" || arch == "aarch64")]
#[test]
fn sums() {
    same!(sum(3, 4), 7);
}
```

A letter behind a colon chooses another name of the same register, as in `{0:w}` for the 32 bits of
one on ARM64. The letters are those of GCC and Clang for each processor.

## What to look out for

- Name everything that the instructions change. The compiler believes you, and keeps other values in
  all other registers.
- The text is for one processor. Choose it with [`when`](attributes.md#when).
- It does not run in the compiler, so no [constant](constants.md) can use it.
- [Atomics](atomics.md) and the functions of [integers](core.md#texts-and-numbers), such as
  `trailingzeros`, become single instructions already, and work on each processor.

`forbid = asm` in `cask.lem` keeps assembly out of a whole cask.
