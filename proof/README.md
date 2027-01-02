# The proof of the rules for borrows

`melo` checks who owns and who borrows what in about 1600 lines of C. This folder has the rules of
these checks, a proof that they are right, and a small checker that looks at the work of the
compiler again. It needs [Lean 4](https://lean-lang.org), and nothing else.

```sh
cd proof
lake build                            # checks the proof, and builds `audit`
melo check -p main.txt main.me         # the compiler writes what it claims
.lake/build/bin/audit main.txt        # the proven checker looks at it
```

| File                | What it has                                                      |
| ------------------- | ---------------------------------------------------------------- |
| `Melo/Machine.lean` | what a function does with references, and what must never happen |
| `Melo/Check.lean`   | the checker, which only compares and searches nothing            |
| `Melo/Safe.lean`    | the result, `safe`; the other files lead to it                   |
| `Main.lean`         | `audit`, which reads what `melo check -p` wrote                  |
| `test/wrong.txt`    | false claims, each of which has to be refused                    |

To believe the result, read `Machine.lean` and the last theorem of `Safe.lean`. Lean checks the
rest.

## What is proven

In the machine, each reference has the memory that it points to, and an access breaks all references
to this memory that it did not go through, if it writes or if they are `&mut`. If the checker
accepts a function, then on each way through it

- no reference is used after something broke it,
- nothing is read that has no value, or that was moved,
- the result only borrows from the parameters that the function names.

## What is not

- **The translation.** `cask/check` turns the MIR of a function into operations of the
  machine. A mistake there can hide one of the compiler.
- **Calls.** A call does what the function it calls says of itself. Each function is checked against
  that, but that this is enough for the whole program is not proven.
- **Some functions.** References to what has references itself, generators, functions that store
  references, and references into patterns for lists are not in the model. `audit` counts them: 263
  of 2826 functions of `cask/melo/test/run`. It accepts all others.
- **The rest.** `unsafe` code, conditional drops, the later passes, LLVM and the linker are trusted.
