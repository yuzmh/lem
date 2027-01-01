# Names of when

`when` keeps an item or a statement only if its condition is true. What is left out is parsed, and
not checked:

```rust
#[when(os == "linux")]
fn lines() -> u32 {
    10
}

#[when(os != "linux")]
fn lines() -> u32 {
    13
}

#[when(arch == "x86_64" && has(avx512f))]
fn wide() -> bool {
    true
}

#[when(!(arch == "x86_64" && has(avx512f)))]
fn wide() -> bool {
    false
}

#[test]
fn chosen() {
    assert!(lines() >= 10 && (wide() || true));
}
```

| Name            | Value                                                                                            |
| --------------- | ------------------------------------------------------------------------------------------------ |
| `os`            | the [system](../tool/target.md#names): `"linux"`, `"windows"`, `"none"`, and so on               |
| `arch`          | the processor, such as `"x86_64"` or `"aarch64"`                                                 |
| `abi`           | the library for C, such as `"gnu"` or `"musl"`                                                   |
| `target`        | all three, such as `"linux/x86_64-gnu"`                                                          |
| `word`          | the bits of an address: `"64"`, `"32"` or `"16"`                                                 |
| `little`, `big` | whether the lowest byte of a number is first, or last                                            |
| `unix`, `libc`  | whether the system is like Unix, and has a library for C                                         |
| `profile`       | the [profile](../tool/prof.md), such as `"max"`                                                  |
| `debug`         | whether the program has information for debuggers                                                |
| `test`, `bench` | whether `melo test` or `melo bench` builds this cask, and not one that needs it                  |
| `root`          | whether the processor has an instruction for square roots                                        |
| `simd`          | whether `core` and `alloc` use vectors; `-d simd=false` and `-d simd` choose it by hand          |
| `has(f)`        | whether the processor of the build has this [feature](../tool/target.md#processors-and-features) |
| others          | what the command line gives with `-d NAME=VALUE`, as a text                                      |

They are joined with `==`, `!=`, `&&`, `||` and `!`. This program is for a server or a desktop:

```melo
#[when(kind == "server")]
fn threads() -> u32 { 64 }
```

```sh
melo build -d kind=server
```

