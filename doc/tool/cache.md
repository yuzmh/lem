# Cache

On this page: what `lem` keeps between builds, and how to remove it.

`lem` keeps what took long to make in the folder `out/` of the cask, beside the programs:

| Folder       | What it has                     | Why                                          |
| ------------ | ------------------------------- | -------------------------------------------- |
| `out/obj/`   | object files                    | LLVM takes most of the time of a build       |
| `out/proof/` | answers of proofs               | Z3 is only asked once about a condition      |
| `out/cask/`  | sources of dependencies         | those from Git, at the commit of `cask.lock` |
| `out/last/`  | what each program was made from | nothing is read again if nothing changed     |
| `out/lto/`   | what the linker keeps           | [LTO](prof.md#lto) takes long                |

All of `out/` can be deleted at any time, and `lem clean` does that. The next build is slower then,
and makes the same programs.

## Make it smaller

`lem prune` removes only what is of no use any more, and says how much that was:

- object files that are in none of the programs that are there, such as those of an older source;
- sources of dependencies that `cask.lock` does not name;
- what the linker keeps for [LTO](prof.md#lto), since nothing tells which programs need it.

Programs stay, and the next build only has to do the LTO again. Without that, files go by themselves
when no build has needed them for two weeks, and the oldest ones go when there is more than 1 GB.

## When it is used

The compiler reads and checks the whole program each time, which takes about 1 ms for 1000 lines.
Then it divides the functions into units. The key of a unit is a hash of all that its machine code
depends on:

- the functions in it, and those that it copies from other units;
- the profile, the processor and the other flags;
- `lem` itself, LLVM and Z3.

A unit whose key is there already is not compiled. So nothing has to be tracked, and a file that is
too old cannot be used by mistake. A change that does not matter, such as a comment, compiles
nothing.

If no file has changed at all, not even one that was looked for and missing, `lem` does nothing.

## Look at it

`-t` shows how many units came from the cache, and what took long:

```sh
lem build -t
```

Each profile and each set of flags has keys of its own. Changing between two of them compiles
nothing again.

## In CI

Keep `out/` between two runs to save time. Keys do not depend on the path or the time, so it can be
copied to another folder or computer with the same `lem`. Only builds with `-g` need the same path,
which debuggers look for.

Each file has a hash of its bytes in its name. One that is damaged, such as after a computer has
stopped in the middle of a build, is made again.

If you suspect the cache, compare: a build after `lem clean` has the same bytes as one before.

Next: [Debugging](debug.md).
