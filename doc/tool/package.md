# Packages

A package is a folder with a file `package.lem`. `lem new app` makes one:

```text
app/
  package.lem      the configuration, written by people
  package.lock     exact versions of dependencies, written by lem
  src/main.em      the program; src/lib.em is what other packages see
  out/PROFILE/app  what a build makes
  .lem/            the cache, a hidden folder; safe to delete
  .gitignore       /out/ and /.lem/
```

`lem init` does the same in the folder where you are. `-l` makes a library, with `src/lib.em` in
place of `src/main.em`. A package can have both. `package.lock` comes with the first dependency from
Git.

Put `package.lem`, `package.lock` and `src/` into Git, and leave out the rest.

## package.lem

```text
# What this package is.
name = app
version = 0.1.0
link = z m
forbid = asm

[depend]
maths = ../maths
json = https://example.org/json.git v1.2.0

[speed]
cpu = native
```

The format has three kinds of lines, and no more:

- `key = value`. The value is the rest of the line. There are no quotes and no escapes.
- `[section]` begins a section, which goes on up to the next one.
- `# comment`, also behind a value.

A list is several words with spaces between them. Nothing is nested. An unknown key is an error, so
a typing mistake does not go unnoticed.

## Keys

These stand at the start of the file, before the first section:

| Key                           | Meaning                                                  | Without it            |
| ----------------------------- | -------------------------------------------------------- | --------------------- |
| `name`                        | the name, in small letters, digits and `_`               | an error              |
| `version`                     | the version of the package                               |                       |
| `profile`                     | the [profile](profiles.md) of `run` and `test`           | `minimal`             |
| `link`                        | the [libraries](#libraries) for C                        | only that of C itself |
| `enable`, `disable`, `forbid` | [features](../language/features.md) of the whole package |                       |

## Profiles

A section with the name of a [profile](profiles.md) changes it for this package:

| Key     | Meaning                                                   |
| ------- | --------------------------------------------------------- |
| `cpu`   | the processor: `native`, `x86-64-v3`, and so on. As `-a`. |
| `lto`   | `none`, `thin` or `full`. As `-l:`.                       |
| `debug` | `yes` or `no`: information for debuggers. As `-g`.        |

```text
[speed]
cpu = x86-64-v3
lto = full
debug = yes
```

## Dependencies

Each line of `[depend]` is a name and a place:

```text
[depend]
maths = ../maths
json = https://example.org/json.git v1.2.0
```

- A path is a folder with a package, seen from this `package.lem`.
- A URL is a Git repository. The tag, branch or commit to use stands behind it, and has to be there.

The name is what the source calls it. It does not have to be the name that the package has itself:

```text
use json::parse;

fn main() { maths::one(); }
```

Only the names that are `pub` in its `src/lib.em` and in its other modules are visible. A dependency
can have dependencies, too, and `lem` finds them. `lem tree` shows all of them. One name stands for
one package in the whole program, and packages cannot need each other in a circle.

A dependency keeps its own features, but gets your profile. `link` of all packages is joined.

## package.lock

A branch or a tag can move. So `package.lock` has the exact commit of each repository, one in a
line:

```text
json https://example.org/json.git v1.2.0 3f2a9c0d5e8b7714a6c1f09e2b8d4c57a1e60f3b
```

These are the name, the URL, what `package.lem` asks for, and the commit. A commit is a hash of all
files in it, so everybody builds the same. `lem` writes the file. `lem update` looks for newer
commits of the tags and branches in `package.lem`, and writes it again.

LEM reads repositories itself, with the library libgit2. It is only loaded for this. The sources lie
in the [cache](cache.md), so a build needs no network after the first one.

## Libraries

`link = z m` links with `libz` and `libm`, as `-lz -lm` does. The library for C is always linked. [C
and other languages](../language/ffi.md) shows how to call them.
