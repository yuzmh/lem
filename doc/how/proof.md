# The proof for borrows

A mistake in the check of borrows does not crash the compiler. It lets a wrong program through. So
the rules are written down a second time, in Lean, with a proof that they are right.

```sh
melo check -p main.txt main.me
```

This writes for each function what it does with references, and what the compiler claims for the
start of each block: which loans each local has, who is read later, and what may have no value. A
small checker reads this again. It searches nothing and only looks whether the claims fit, so it is
short enough for a proof.

If it accepts a function, no way through this uses a reference after its value changed or was moved,
or reads what has no value. The proof uses a machine in which each reference has a real address. So
it does not depend on the rules of the compiler, but shows that they are enough.

The checker does not replace the one in the compiler, which also has to explain errors. It looks at
its results in the tests, for all programs of `cask/melo/test/run`.

[`proof/`](https://github.com/yuzmh/melo/tree/main/proof) says how to run it, and lists what is not
proven. The most important: the step from MIR to the model, and functions with references to
references, which are only counted.
