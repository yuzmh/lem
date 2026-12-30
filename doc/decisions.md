# Decisions

All numbers are from a Ryzen 5 5500 with 12 threads, Linux, and LLVM 23.1.7.

**No passes of LLVM in debug builds, and `O2` in release.** For 400 functions, in ms (`cmake --build
build -t benchllvm`):

| Passes | Code generator | IR   | Passes | Code |
| ------ | -------------- | ---: | -----: | ---: |
| none   | level 0        |  1.6 |      0 |   19 |
| none   | level 1        |  1.5 |      0 |  184 |
| `O1`   | level 1        |      |    726 |  948 |
| `O2`   | level 2        |      |   1299 | 1769 |
| `O3`   | level 3        |      |   1492 | 2079 |

**LLVM and Z3 are loaded when they are needed.** Linked, they cost 6.5 ms and 3.3 ms at each start,
also for `lem check`.

**Z3 gets integers, not bit vectors.** A warm query takes 0.06 ms against 0.5 ms. Ranges prove that
a number fits before it is one.

**One typed form, MIR.** A second one between the tree and MIR would only repeat the types. The walk
that checks also writes.

**No MLIR.** One language with one level of optimization gains nothing from it.

**Borrowing is inferred from bodies.** This removes lifetimes from the language. The price is that a
body is a part of the interface, and that references cannot be stored behind references yet.

**Checks stay in release builds.** They are the definition of `+` and `a[i]`. `+%` is there for
those who want to wrap, and `#[no_panic]` for those who want a proof.

**64 functions in a unit.** For 2000 functions with `-r`: 512 take 1.54 s, 256 take 1.14 s, 128 take
1.14 s and 64 take 0.99 s, which also needs the least memory.

**Copies of small functions end after three calls.** Without an end, a chain of 2000 calls was
copied to all units, and a release build took 4.2 s instead of 1.5 s.

**The manifest is LEM.** Inner attributes already say what a package needs.

**Only expression macros so far.** They share the engine of `const fn`. The other kinds should use
it too, and need lists of items in quotations first.
