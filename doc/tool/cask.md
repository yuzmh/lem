# Casks

On this page: what a cask is, and the file that describes it. All keys are in the
[reference](../ref/cask.md).

A _cask_ is a folder with a file `cask.melo`: a program, a library, or both. `melo new app` makes
one:

```text
app/
  cask.melo         the configuration
  src/main.me       the program; src/lib.me is the library, which other casks see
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
name = app
version = 0.1.0
link = z m

[dep]
maths = ../maths
json = https://example.org/json.git v1.2.0

[max]
cpu = x86-64-v3
```

What the cask is stands at the top. Only `name` is needed. Sections come behind it:

| Section                    | What it says                                     |
| -------------------------- | ------------------------------------------------ |
| `[dep]`                    | the [casks](dep.md) that this one needs          |
| `[bin]`                    | its [programs](#several-programs)                |
| `[max]`, or `raw dev min`  | changes this [profile](prof.md#change-a-profile) |
| `[linux/aarch64]` and such | changes this [target](target.md#in-caskmelo)     |

A value is the rest of its line, without quotes or escapes, and a list has spaces between its words.
`#` begins a comment, also behind a value. An unknown section or key is an error.

## Several programs

A cask can have a library, one program, or many. `[bin]` names each program and its first file:

```ini
name = tools

[bin]
tools = src/main.me
word-count = src/count.me
```

With `src/lib.me`, a program sees the library by the name of the cask, as all others do:

```melo
fn main() {
    tools::start();
}
```

`melo build` builds all of them, and `melo run -k word-count` runs one. `melo check` also looks at
the library, and `melo test` runs its tests. Without `[bin]`, `src/main.me` is the only program, and
has the name of the cask.

## Libraries of C

`link = z m` links with `libz` and `libm`. The library for C is always linked where
a system has one. [Calling C](../tour/ffi.md) shows how to call them.

Next: [Dependencies](dep.md).
