# Paths

Take paths apart and put them together. They are texts, and `std::path` only looks at them, except
`full`.

```rust
use std::path;

#[test]
fn parts() {
    same!(path::name("a/b.tar.gz"), "b.tar.gz");
    same!(path::ext("a/b.tar.gz"), "gz");
}
```

## Functions

| Function           | For `a/b.tar.gz` | What it gives                               |
| ------------------ | ---------------- | ------------------------------------------- |
| `name(p)`          | `b.tar.gz`       | the last name, or nothing for a root        |
| `stem(p)`          | `b.tar`          | the name without its ending                 |
| `ext(p)`           | `gz`             | behind the last `.` of the name, or nothing |
| `parent(p)`        | `a`              | without the last name, or nothing           |
| `join(p, more)`    |                  | `more` in the folder `p`                    |
| `with_ext(p, ext)` | `a/b.tar.zip`    | another ending; `""` removes it             |
| `parts(p)`         | `a`, `b.tar.gz`  | the names, without root and separators      |
| `issep(c)`         |                  | whether a byte parts names                  |
| `full(p)`          |                  | from the root, without `.` and `..`         |

```rust
use std::path;

fn main() {
    println!("{}", path::join("docs", "guide.md"));
    println!("{}", path::with_ext("docs/guide.md", "html"));

    for part in path::parts("/usr/local/lib") {
        println!("{part}");
    }
}
```

On Linux and macOS:

```text
docs/guide.md
docs/guide.html
usr
local
lib
```

`join` returns `more` itself if it starts at a root. A name that starts with `.`, such as
`.profile`, has no ending.

## full

`full` makes a path from the root out of a relative one with the current folder, and reads `.` and
`..` as texts, so a symbolic link in front of `..` is not followed. It fails if the current folder
is gone.

## Systems

Names are parted by `/`, and on Windows also by `\`, with drives such as `C:` and shares such as
`\\server\share`. `join` puts the separator of the system.

Next: [Programs](proc.md).
