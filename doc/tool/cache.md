# Cache

On this page: what `melo` keeps between builds, and how to remove it.

`melo` keeps what took long to make in the folder `out/.cache/` of the cask:

| Folder   | What it has                     | Why                                          |
| -------- | ------------------------------- | -------------------------------------------- |
| `obj/`   | object files                    | LLVM takes most of the time of a build       |
| `proof/` | answers of proofs               | Z3 is only asked once about a condition      |
| `cask/`  | sources of dependencies         | those from Git, at the commit of `cask.lock` |
| `lib/`   | the standard casks, checked     | for another target or `-d`, `-g` and `-s`    |
| `last/`  | what each program was made from | nothing is read again if nothing changed     |
| `lto/`   | what the linker keeps           | [LTO](prof.md#lto) takes long                |

The folder can be deleted at any time, and `melo clean` removes all of `out/`. The next build is
slower then, and makes the same programs.

## Make it smaller

`melo prune` removes only what is of no use any more, and says how much that was:

- object files that are in none of the programs that are there, such as those of an older source;
- sources of dependencies that `cask.lock` does not name;
- what the linker keeps for [LTO](prof.md#lto), since nothing tells which programs need it.

Programs stay, and the next build only has to do the LTO again. Without that, files go by themselves
when no build has needed them for two weeks, and the oldest ones go when there is more than 1 GB.

## When it is used

The compiler reads and checks the whole program each time, which takes about 1 ms for 1000 lines.
The standard casks are not read again: a file `.mlib` has all that the compiler knows of them, with
the checked [MIR](../how/stages.md) of their functions. Those for your system come with `melo`, one
of 5 MB for each profile. For another target, other settings, or after a change in one of these
casks, the first command makes a new one in the cache, which takes 45 ms. `-n`, and `-c`, `-m` and
`-p` of `melo check`, do without it.

Then it divides the functions into units. The key of a unit is a hash of all that its machine code
depends on:

- the functions in it, and those that it copies from other units;
- the profile, the processor and the other flags;
- `melo` itself, LLVM and Z3.

A unit whose key is there already is not compiled. So nothing has to be tracked, and a file that is
too old cannot be used by mistake. A change that does not matter, such as a comment, compiles
nothing.

If no file has changed at all, not even one that was looked for and missing, `melo` does nothing.

## Look at it

`-t` shows how many units came from the cache, and what took long:

```sh
melo build -t
```

Each profile and each set of flags has keys of its own. Changing between two of them compiles
nothing again.

## In CI

Keep `out/.cache/` between two runs to save time. Keys do not depend on the path or the time, so it
can be copied to another folder or computer with the same `melo`. Only builds with `-g` need the
same path, which debuggers look for.

Each file has a hash of its bytes in its name. One that is damaged, such as after a computer has
stopped in the middle of a build, is made again.

If you suspect the cache, compare: a build after `melo clean` has the same bytes as one before.

Next: [Debugging](debug.md).
