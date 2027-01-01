# Environment

The words of the command line and the variables of the environment. They are in `std::env`.

```rust
use std::env;

fn main() {
    let all = env::args();

    println!(all.len(), " words, the first is ", all[0]);
}
```

## Functions

| Function           | Result                                               |
| ------------------ | ---------------------------------------------------- |
| `args()`           | the command line, with the name of the program first |
| `var(name)`        | a variable, or `None` if it is not there             |
| `vars()`           | all variables, as pairs of name and value            |
| `set(name, value)` | sets one for this program and those it starts        |
| `home()`           | the folder of the user, or `None`                    |
| `own()`            | the path of the program itself, or `None`            |

A value that is not UTF-8 makes `var` give a text with `U+FFFD` in its place. `set` fails for a
name with `=` or a zero.

```rust
use std::env;

#[test]
fn variables() {
    #[unsafe(mem)]
    env::set("MELO_COLOR", "green").get();
    same!(env::var("MELO_COLOR").map(|x| &*x == "green"), Some(true));
    assert!(env::var("MELO_NOT_THERE").none());
}
```

`set` needs `#[unsafe(mem)]`: systems like Unix let no thread set a variable while another one reads
any, which many functions of C do. Call it before there are threads. For another program, use
[`Cmd::env`](proc.md).

## Words of the command line

There is no parser for flags in `std`. Look through `args` in a loop:

```rust
use alloc::Str;
use std::env;

fn main() {
    let mut loud = false;
    let mut names: alloc::Vec<Str> = alloc::Vec::new();

    for word in &env::args()[1..] {
        if *word == "-l" {
            loud = true;
        } else {
            names.push(word.clone());
        }
    }

    println!(names.len(), " names, loud: ", loud);
}
```

```text
0 names, loud: false
```

## Systems

On Windows, names of variables do not care about the case of letters. WebAssembly with WASI gets
its words and variables from who runs it, and `set` works only in the program itself.

Next: [Time](time.md).
