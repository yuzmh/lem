# First program

On this page you make a program, run it, change it, and test it. It needs an
[installed](install.md) `lem`.

## Make a cask

A _cask_ is a folder with a program or a library in it. `lem new` makes one:

```sh
lem new hello
cd hello
```

The folder has a file `cask.lem` with the name of the cask, and the program in `src/main.em`. The
other files are a first test and a first measurement:

```text
hello/
  cask.lem
  src/main.em
  test/all.em
  bench/all.em
  .gitignore
```

## Run it

`src/main.em` holds this:

```rust
fn main() {
    println!("Hello from LEM");
}
```

```sh
lem run
```

`lem run` compiles the program and starts it. A program begins at the function `main`. `println!`
writes its arguments and ends the line. The `!` says that it is a _macro_, which may take any number
of arguments.

## Change it

Give the program a function, and print what it returns:

```rust
fn area(width: u32, height: u32) -> u32 {
    width * height
}

fn main() {
    println!("area: ", area(3, 4));
}
```

This prints `area: 12`. The arguments of `println!` are written one behind the other; there are no
`{}` in the text. Each parameter has a type, the type of the result stands behind `->`, and the
last value of the body is the result.

## Make a mistake

Put a `;` behind `width * height`, and run again:

```text
src/main.em:2:11: error: expected `u32`, but the `;` behind this drops it
```

With the `;`, the value is thrown away, and the body has no result.
The error names the file, the line and the column, and shows the line under it.

## Test it

A function with `#[test]` is a test. Put one next to what it tests:

```rust
fn area(width: u32, height: u32) -> u32 {
    width * height
}

#[test]
fn small_areas() {
    assert!(area(3, 4) == 12);
}
```

```sh
lem test
```

```text
ok     small_areas
ok     test/all::works
2 passed, 0 failed
```

`assert!` ends the program if its condition is false, and the test fails then. `test/all::works` is
the test that `lem new` wrote.

## Build it

```sh
lem build
./out/max/hello
```

`lem build` makes a program that is optimized for speed. `lem run` and `lem test` skip the
optimizer, so that they are quick. [Profiles](tool/prof.md) says more.

A small program also works without a cask. Save it as `hello.em` and type `lem run hello.em`.

Next: [the tour](tour/index.md), which goes through the language one idea at a time.
