# Cache

On this page: what `melo` keeps between builds, and how to remove it.

`melo` keeps what took long to make in the folder `out/.cache/` of the cask:

| Folder   | What it has                     | Why                                          |
| -------- | ------------------------------- | -------------------------------------------- |
| `obj/`   | object files                    | LLVM takes most of the time of a build       |
| `proof/` | answers of proofs               | Z3 is only asked once about a condition      |
| `cask/`  | sources of dependencies         | those from Git, at the commit of `cask.lock` |
| `lib/`   | the standard casks, checked     | for another target or `-d`, `-g` and `-s`    |
| `last/`  | what each command used and said | nothing is read again if nothing changed     |
| `lto/`   | what the linker keeps           | [LTO](prof.md#lto) takes long                |

The folder can be deleted at any time, and `melo clean` removes all of `out/`. The next build is
slower then, and makes the same programs.

The object index uses the full key and checks the file contents before reuse. A compiler keeps
one file of proof answers per cache, sorted by key. Both `melo` and `melsp` read that file.
A partial write or a damaged checksum causes a fresh check.

## Make it smaller

`melo prune` checks the targets of the whole workspace. It removes:

- unchanged outputs in `out/` whose recorded target or entry file is gone;
- their build records and those of outputs you already deleted;
- cached objects that no remaining build uses;
- downloaded casks absent from a nonempty `cask.lock`.

It leaves custom paths (`-p`), files you edited and outputs without ownership records alone.
It also keeps the results of checks, proof answers and LTO files. A second run with no changes
removes nothing.

The automatic cache limit is separate. Files go when no build has needed them for two weeks,
and the oldest ones go when there is more than 1 GB.

## When it is used

If no file has changed since the last build, `melo` is done in half a millisecond. Else it reads and
checks the program again. Of other casks, such as the standard ones, it only reads the functions
that the program uses.

`melo check` keeps what it said, too, and says it again if nothing has changed. In a workspace, it
looks at all casks at once, so that each function is checked only once.

After a change in the body of a function, it only checks that one again. It checks all if the change
can matter to others: outside of bodies, in what the result borrows or the function may do, in a
small function that goes into its callers, or in one that runs in the compiler. It also does so
before it tells an error or a warning, so what it says never depends on the cache.

`melo test` and `melo bench` do the same with [results that were good](test.md#run-them).

To build, it then divides the functions into units. The key of a unit is a hash of all that its
machine code depends on:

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
