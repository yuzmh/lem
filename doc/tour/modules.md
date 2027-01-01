# Modules

On this page: how code is split into files, and who sees what.

## A file is a module

Each file is a module, and its place gives the name. Nothing declares it.

| File               | Module               |
| ------------------ | -------------------- |
| `src/main.me`      | the program          |
| `src/lib.me`       | what other casks see |
| `src/shapes.me`    | `shapes`             |
| `src/math/area.me` | `math::area`         |
| `src/math/mod.me`  | `math`               |

A folder `src/math/` is a module too. Its own items are in `mod.me` inside it, or in the file
`src/math.me` beside it. Both may be missing, and having both is an error. That file names the
others in the folder directly: `area::circle` is enough there.

## Using another module

`use` brings a name into the module. Without it, write the whole path.

```melo
use shapes::Square;          // from src/shapes.me
use math::area::{self, circle as disk};
```

Braces take several names, `self` is the module before them, and `as` renames. `pub use` passes a
name on.

## Modules in a file

A module can also stand in a file, with its items in braces.

```rust
mod shapes {
    pub struct Square {
        pub side: u32,
    }

    impl Square {
        pub fn area(&self) -> u32 {
            square(self.side)
        }
    }

    fn square(x: u32) -> u32 {
        x * x
    }
}

use shapes::Square;

#[test]
fn modules() {
    assert!(Square { side: 3 }.area() == 9);
}
```

## Private by default

An item, a field or a function is visible in its own module and in the modules inside it. `pub`
makes it visible to everyone.

```melo
mod shapes {
    pub fn area() {}

    fn helper() {}
}

fn main() {
    shapes::helper(); // error: `shapes::helper` is private
}
```

Fields are private too. A struct with a private field cannot be made outside its module, so its
functions decide what goes into it:

```melo
mod shapes {
    pub struct Square {
        side: u32,
    }
}

fn main() {
    let s = shapes::Square { side: 1 }; // error: the field `side` is private
}
```

The functions of an `impl` and its constants need `pub` too, but not those of an `impl` for a trait.
They are as visible as the trait, and the variants of an enum as the enum. There is nothing between
private and public, such as `pub(crate)` of Rust.

## Names that are always there

The items of [`core`](../cask/core.md), such as `Option`, need no `use`. Your own item with the same
name wins, so a new name in `core` breaks nothing.

## Which files are read

`melo build` and `melo run` read the modules that the program names. `melo check` and `melo test`
read every file in `src/`, so a file that nobody uses is still checked, and its tests run.

Other casks are named in [`cask.melo`](../tool/dep.md).

Next: [Refinements](refine.md).
