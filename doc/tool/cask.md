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

`lem init` does the same in the folder where you are. `-l` makes a library, with `src/lib.em` in
place of `src/main.em`.

`lem` writes `out/PROFILE/app`, the [cache](cache.md) `.lem/`, and `cask.lock` once there is a
dependency from Git. Put `cask.lock` into Git, and leave out the other two.

## cask.lem

```text
# What this cask is.
name = app
version = 0.1.0
link = z m

[depend]
maths = ../maths
json = https://example.org/json.git v1.2.0

[fast]
cpu = x86-64-v3
```

There are three kinds of lines:

- `key = value`. The value is the rest of the line, without quotes or escapes. A list has spaces
  between its words.
- `[section]`, which goes on up to the next one.
- `# comment`, also behind a value.

An unknown key is an error.

## Keys

These stand before the first section:

| Key                           | Meaning                                               | Without it            |
| ----------------------------- | ----------------------------------------------------- | --------------------- |
| `name`                        | small letters, digits and `_`                         | an error              |
| `version`                     | the version of the cask                               | `0.0.0`               |
| `profile`                     | the [profile](profiles.md) of `run` and `test`        | `min`                 |
| `target`                      | the [target](targets.md) to build for                 | this computer         |
| `link`                        | [libraries](#libraries) of C                          | only that of C itself |
| `enable`, `disable`, `forbid` | [features](../language/features.md) of the whole cask |                       |

## Profiles

A section with the name of a [profile](profiles.md) changes it for this cask:

| Key     | Meaning                                                                                         |
| ------- | ----------------------------------------------------------------------------------------------- |
| `lto`   | `none`, `thin` or `full`, as `-l:`                                                              |
| `debug` | `yes` or `no`: information for debuggers, as `-g`                                               |
| others  | [settings of the machine](targets.md#settings-of-the-machine), such as `cpu`, `with` and `tune` |

`[target NAME]` does the same for a [target](targets.md#settings), with `root`, `run` and the same
settings.

## Dependencies

Each line of `[depend]` is a name and a place:

```text
[depend]
maths = ../maths
json = https://example.org/json.git v1.2.0
```

- A path is the folder of a cask, seen from this `cask.lem`.
- An address is a Git repository. The tag, branch or commit stands behind it.

The name is the one that the source uses:

```text
use json::parse;

fn main() {
    maths::one();
}
```

Only what is `pub` can be used. Dependencies have dependencies, too, and `lem tree` shows all of
them. One name stands for one cask in the whole program, and casks cannot need each other in a
circle. Each keeps its own features, and gets your profile.

The [standard casks](../language/core.md) need no line. `core = ../mine` puts another one in the
place of `core`, and `core = none` leaves it out.

## cask.lock

Branches and tags can move, so `cask.lock` has the exact commit of each repository:

```text
json https://example.org/json.git v1.2.0 3f2a9c0d5e8b7714a6c1f09e2b8d4c57a1e60f3b
```

`lem` writes this file. `lem update` looks for newer commits of the same tags and branches, and
writes it again. Later builds need no network, as the sources are in the [cache](cache.md).

## Libraries

`link = z m` links with `libz` and `libm`. The library for C is always linked where a system has
one. [C and other languages](../language/ffi.md) shows how to call them.
