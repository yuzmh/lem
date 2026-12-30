# Modules

## Files

Each file is a module, and its place tells the name. Nothing declares it:

| File               | Module               |
| ------------------ | -------------------- |
| `src/main.em`      | the program          |
| `src/lib.em`       | what other casks see |
| `src/shapes.em`    | `shapes`             |
| `src/math/area.em` | `math::area`         |

A folder is a module as well, and has the items of the file with the same name next to it:
`src/math.em` for `src/math/`. This file does not need to exist.

A module can also stand in a file, with its items in braces:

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

## Who sees what

An item, a field or a function is only visible in its own module and in those inside of it. `pub`
makes it visible to all. A struct with a hidden field cannot be made outside of its module, so its
own functions decide what is in it. The variants of an enum are as visible as the enum.

## Use

`use` gives a name of another module to this one:

```text
use math::area;
use math::area::{self, square, circle as disk};
use maths::one;             // from the cask `maths`
```

- A path begins in this module, at the root of the cask, or with the name of a cask from
  [`cask.lem`](../tool/cask.md#dependencies). The [standard casks](core.md) are always known.
- Braces hold several names, also of modules further in. `self` is the module before them.
- `as` gives another name.
- `pub use` passes a name on, as if it were declared here.

## Names that are always there

The items of [`core`](core.md), such as `Option`, need no `use`. An item of your own with the same
name wins, so nothing breaks when `core` gets a new name.

## What a build reads

`lem build` and `lem run` read the modules that the program names. `lem check` and `lem test` read
all files in `src/`, so a file that nobody uses is checked, and its tests run.
