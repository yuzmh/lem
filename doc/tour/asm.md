# Assembly

On this page: writing single instructions of a processor.

## asm!

`asm!` puts instructions into a function. It needs `#[unsafe(asm)]`, and code for one processor
needs [`when`](../ref/when.md).

```rust
#[when(arch == "x86_64")]
fn add(a: u64, b: u64) -> u64 {
    let mut c = a;

    #[unsafe(asm)]
    asm!("add {0}, {1}", inout("any") c, in("any") b);

    c
}

#[when(arch == "x86_64")]
#[test]
fn added() {
    same!(add(3, 4), 7);
}
```

`"any"` lets the compiler choose the register. `{0}` and `{1}` in the text are the registers of the
arguments, in order.

## Arguments

| Argument            | Meaning                                                         |
| ------------------- | --------------------------------------------------------------- |
| `in("reg") x`       | `x` is in this register before                                  |
| `out("reg") x`      | the variable `x` gets the register after; needs no value before |
| `inout("reg") x`    | both                                                            |
| `clobber("reg")`    | the instructions change this register                           |
| `clobber("memory")` | they read or write memory that is no argument                   |

A fixed register is named, as here:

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

A letter behind a colon takes another name of a register, as `{0:w}` for the 32 bits on ARM64. The
letters are those of GCC and Clang.

## Care

- Name everything that the instructions change. The compiler believes you, and keeps other values in
  all other registers.
- The text is for one processor.
- It cannot run in the compiler, so no [constant](consts.md) can use it.
- [Atomics](atomics.md) and the functions of [numbers](../cask/num.md) already become single
  instructions, on every processor. Try them first.

`forbid = asm` in `cask.melo` keeps assembly out of a cask.

Next: [Calling C](ffi.md).
