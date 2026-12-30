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
| `clobber("reg")`    | the instructions change this register                                |
| `clobber("memory")` | they read or write memory that is not an argument                    |

```rust
// Which registers the system saves for each thread, as bits.
#[when(arch == "x86_64")]
fn saved() -> u32 {
    let low: u32;

    #[unsafe(asm)]
    asm!("xgetbv", in("ecx") 0u32, out("eax") low, clobber("edx"));

    low
}

#[when(arch == "x86_64")]
#[test]
fn floats() {
    assert!(saved() & 1 == 1);
}
```

- Name everything that the instructions change. The compiler believes you, and keeps other values in
  all other registers.
- The text is for one processor. Use [`when`](attributes.md#when), and have a function for others.
- It does not run in the compiler, so no [constant](constants.md) can use it.
- Before you write some, look at [vectors](simd.md) and [atomics](atomics.md). They become the same
  instructions, and work on each processor.

The [feature](features.md) `asm` turns it off, and `forbid = asm` in `package.lem` does so for a
whole package.
