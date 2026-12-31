# Modules

On this page: how code is split into files, and who sees what.

## A file is a module

Each file is a module, and its place gives the name. Nothing declares it.

| File               | Module               |
| ------------------ | -------------------- |
| `src/main.em`      | the program          |
| `src/lib.em`       | what other casks see |
| `src/shapes.em`    | `shapes`             |
| `src/math/area.em` | `math::area`         |
| `src/math/mod.em`  | `math`               |

A folder `src/math/` is a module too. Its own items are in `mod.em` inside it, or in the file
`src/math.em` beside it. Both may be missing, and having both is an error. That file names the
others in the folder directly: `area::circle` is enough there.

## Using another module

`use` brings a name into the module. Without it, write the whole path.

```lem
use shapes::Square;          // from src/shapes.em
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

```lem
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

```lem
mod shapes {
    pub struct Square {
        side: u32,
    }
}

fn main() {
    let s = shapes::Square { side: 1 }; // error: the field `side` is private
}
```

The variants of an enum are as visible as the enum.

## Names that are always there

The items of [`core`](../cask/core.md), such as `Option`, need no `use`. Your own item with the same
name wins, so a new name in `core` breaks nothing.

## Which files are read

`lem build` and `lem run` read the modules that the program names. `lem check` and `lem test` read
every file in `src/`, so a file that nobody uses is still checked, and its tests run.

Other casks are named in [`cask.lem`](../tool/dep.md).

Next: [Refinements](refine.md).
