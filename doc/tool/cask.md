# Casks

On this page: what a cask is, and the file that describes it. All keys are in the
[reference](../ref/cask.md).

A _cask_ is a folder with a file `cask.melo`: a program, a library, or both. `melo new app` makes
one:

```text
app/
  cask.melo         the configuration
  src/main.me      the program; src/lib.me is what other casks see
  test/all.me      tests that only see what is public
  bench/all.me     measurements
  .gitignore       leaves out what melo writes
```

`melo new .` does the same in the folder where you are. `-l` makes a library, with `src/lib.me` in
place of `src/main.me`. All commands also work in folders inside a cask.

`melo` writes `out/`, with a folder for each profile and the [cache](cache.md), and `cask.lock` once
there is a dependency from Git. Put `cask.lock` into Git, and leave `out/` out.

## cask.melo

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

Only `[cask]` with a `name` is needed. An unknown section or key is an error.

| Section          | What it says                                                |
| ---------------- | ----------------------------------------------------------- |
| `[cask]`         | the name and the version                                    |
| `[build]`        | the profile, the target and the libraries of C              |
| `[dep]`          | the [casks](dep.md) that this one needs                     |
| `[feat]`         | the [features](../tour/features.md) that the source may use |
| `[profile NAME]` | changes a [profile](prof.md#change-a-profile)               |
| `[target NAME]`  | changes a [target](target.md#in-caskmelo)                   |
| `[work]`         | the casks of a [workspace](work.md)                         |

## Libraries of C

`link = z m` under `[build]` links with `libz` and `libm`. The library for C is always linked where
a system has one. [Calling C](../tour/ffi.md) shows how to call them.

Next: [Dependencies](dep.md).
