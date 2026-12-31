# Casks

A _cask_ is a folder with a file `cask.lem`: a program, a library, or both. `lem new app` makes one:

```text
app/
  cask.lem         the configuration
  src/main.em      the program; src/lib.em is what other casks see
  test/all.em      tests that only see what is public
  bench/all.em     measurements
  .gitignore       leaves out what lem writes
```

`lem new .` does the same in the folder where you are. `-l` makes a library, with `src/lib.em` in
place of `src/main.em`. All commands work in the folders inside a cask, too.

`lem` writes `out/PROFILE/app`, the [cache](cache.md) `.lem/`, and `cask.lock` once there is a
dependency from Git. Put `cask.lock` into Git, and leave out the other two.

## cask.lem

```ini
# What this cask is.
[cask]
name = app
version = 0.1.0

[build]
link = z m

[dep]
maths = ../maths
json = https://example.org/json.git v1.2.0

[profile max]
cpu = x86-64-v3
```

There are three kinds of lines:

- `[section]`, which goes on up to the next one.
- `key = value`. The value is the rest of the line, without quotes or escapes. A list has spaces
  between its words.
- `# comment`, also behind a value.

Only `[cask]` with a `name` has to be there. An unknown section or key is an error.

| Section          | What it says                                            |
| ---------------- | ------------------------------------------------------- |
| `[cask]`         | the name and the version                                |
| `[build]`        | what is built, and how                                  |
| `[dep]`          | the [casks](#dependencies) that this one needs          |
| `[feat]`         | the [features](../lang/feat.md) that the source can use |
| `[profile NAME]` | changes a [profile](#profiles-and-targets)              |
| `[target NAME]`  | changes a [target](#profiles-and-targets)               |
| `[work]`         | the casks of a [workspace](#workspaces)                 |

| Section   | Key                           | Meaning                                      | Without it            |
| --------- | ----------------------------- | -------------------------------------------- | --------------------- |
| `[cask]`  | `name`                        | small letters, digits and `_`                | an error              |
|           | `version`                     | the version of the cask                      | `0.0.0`               |
| `[build]` | `profile`                     | the [profile](prof.md) of `run` and `test`   | `dev`                 |
|           | `target`                      | the [target](target.md) to build for         | this computer         |
|           | `link`                        | [libraries](#libraries) of C                 | only that of C itself |
| `[feat]`  | `enable`, `disable`, `forbid` | names of features, for all files of the cask |                       |

### Profiles and targets

`[profile max]` changes the profile `max` for this cask:

| Key     | Meaning                                                                                        |
| ------- | ---------------------------------------------------------------------------------------------- |
| `lto`   | `none`, `thin` or `full`, as `-l`                                                              |
| `debug` | `yes` or `no`: information for debuggers, as `-g`                                              |
| others  | [settings of the machine](target.md#settings-of-the-machine), such as `cpu`, `with` and `tune` |

`[target NAME]` does the same for a [target](target.md#in-casklem), with `root`, `run` and the same
settings.

## Dependencies

Each line of `[dep]` is a name and a place:

```ini
[dep]
maths = ../maths
json = https://example.org/json.git v1.2.0
words = work
```

- A path is the folder of a cask, seen from this `cask.lem`.
- An address is a Git repository. The tag, branch or commit stands behind it.
- `work` is the cask of this name in the [workspace](#workspaces).

If the folder or the repository is a workspace, the cask with this name is taken from it.

`lem add` writes such a line, once it has found the cask:

```sh
lem add ../maths
lem add https://example.org/json.git -t v1.2.0
lem add words                            # one of the workspace
lem add ../maths -n numbers              # the source calls it `numbers`
```

The name is the one that the source uses:

```lem
use json::parse;

fn main() {
    maths::one();
}
```

Only what is `pub` can be used. Dependencies have dependencies, too, and `lem update -l` shows all
of them. One name stands for one cask in the whole program, and casks cannot need each other in a
circle. Each keeps its own features, and gets your profile.

The [standard casks](../lang/core.md) need no line. `core = ../mine` puts another one in the place
of `core`, and `core = none` leaves it out.

## Workspaces

A _workspace_ has several casks that belong together. `lem new -w shop` makes one, and `lem new` in
its folder adds casks to it:

```text
shop/
  cask.lem         the workspace
  cask.lock        the commits for all casks
  front/           a cask, with its cask.lem
  lib/prices/      another one
  out/  .lem/      programs and the cache of all casks
```

The `cask.lem` of the workspace has the section `[work]`:

```ini
[work]
casks = front lib/*
version = 1.2.0

[feat]
forbid = asm

[dep]
json = https://example.org/json.git v1.2.0

[profile max]
cpu = x86-64-v3
```

`casks` lists folders. A pattern such as `lib/*` takes each folder that has a `cask.lem`. The file
can have a `[cask]` as well, and is a cask of the workspace then.

What stands in `[build]`, `[feat]`, `[profile ...]` and `[target ...]` holds for all casks, except
for `link`. A cask can change it for itself, but cannot enable what the workspace forbids. The
version and the places of dependencies are only for those who ask:

```ini
[cask]
name = front
version = work

[dep]
prices = work
json = work
```

`prices` is another cask here, and `json` comes from the `[dep]` of the workspace. So all casks use
the same version of it.

| Command                  | In the folder of the workspace                | In that of a cask |
| ------------------------ | --------------------------------------------- | ----------------- |
| `check build test bench` | all casks, one after the other                | this cask         |
| `run`                    | the cask with a program, if there is only one | this cask         |
| `update -l`              | all casks                                     | this cask         |
| `update prune clean`     | the whole workspace                           | the same          |

`-k NAME` chooses one cask from everywhere: `lem run -k front`.

## cask.lock

Branches and tags can move, so `cask.lock` has the exact commit of each repository:

```text
json https://example.org/json.git v1.2.0 3f2a9c0d5e8b7714a6c1f09e2b8d4c57a1e60f3b
```

`lem` writes this file. `lem update` looks for newer commits of the same tags and branches, and
writes it again. Later builds need no network, as the sources are in the [cache](cache.md).

## Libraries

`link = z m` under `[build]` links with `libz` and `libm`. The library for C is always linked where
a system has one. [C and other languages](../lang/ffi.md) shows how to call them.
