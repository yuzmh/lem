---
hide:
  - navigation
  - toc
  - footer
---

<div class="home" markdown>
<div class="home-top" markdown>

<canvas class="home-slice" aria-hidden="true"></canvas>

# Fast to build. Fast to run.

A systems language with owners and borrows, but no lifetimes to write. What the compiler can prove
costs nothing.

[Get started](start.md){ .md-button .md-button--primary }
[Take the tour](tour/index.md){ .md-button }

Melo runs on Linux, macOS, Windows and FreeBSD.
{ .home-small }

</div>

<div class="grid cards" markdown>

- :material-feather: **No lifetimes**

    ---

    The compiler reads what a function borrows from its body.

    [:octicons-arrow-right-24: What functions return](tour/returns.md)

- :material-shield-check-outline: **Rules in types**

    ---

    A `Percent` above 100 does not compile.

    [:octicons-arrow-right-24: Refinements](tour/refine.md)

- :material-timer-outline: **Quick builds**

    ---

    An unoptimized build of 1000 functions takes 46 ms.

    [:octicons-arrow-right-24: Measurements](tool/perf.md#measurements)

</div>

=== "Right"

    ```rust
    type Percent = u8 where self <= 100;

    #[no_panic]
    fn off(cents: u32, p: Percent) -> u32 {
        (cents as u64 * (100 - p) as u64 / 100) as u32
    }

    fn main() {
        println!("{}", off(2000, 25)); // 1500
    }
    ```

=== "Wrong"

    ```melo
    type Percent = u8 where self <= 100;

    #[no_panic]
    fn off(cents: u32, p: Percent) -> u32 {
        (cents as u64 * (100 - p) as u64 / 100) as u32
    }

    fn main() {
        println!("{}", off(2000, 101)); // error: this value does not fit its type
    }
    ```

</div>
