# Dependencies

On this page: using the casks of others.

## The dep section

Each line of `[dep]` is a name and a place:

```ini
[dep]
maths = ../maths
json = https://example.org/json.git v1.2.0
words = work
```

- A path is the folder of a cask, seen from this `cask.melo`.
- An address is a Git repository, with the tag, branch or commit behind it.
- `work` is the cask of this name in the [workspace](work.md).

If the folder or the repository is a workspace, the cask with this name is taken from it.

## melo add

`melo add` writes the line, after it has found the cask:

```sh
melo add ../maths
melo add https://example.org/json.git -t v1.2.0
melo add words                            # one of the workspace
melo add ../maths -n numbers              # the source calls it `numbers`
```

## Using it

The name is what the source uses, and only what is `pub` can be used:

```melo
use json::parse;

fn main() {
    maths::one();
}
```

Dependencies can have their own, and `melo update -l` lists them all. One name stands for one cask
in the whole program, and casks cannot need each other in a circle. Each keeps its own features, and
gets your profile.

The [standard casks](../cask/index.md) need no line.

## cask.lock

Branches and tags can move, so `cask.lock` records the exact commit of each repository:

```text
json https://example.org/json.git v1.2.0 3f2a9c0d5e8b7714a6c1f09e2b8d4c57a1e60f3b
```

`melo` writes this file. `melo update` looks for newer commits of the same tags and branches, and
writes it again. Later builds need no network, as the sources are in the [cache](cache.md). Loading
from Git needs the library libgit2.

Next: [Workspaces](work.md).
