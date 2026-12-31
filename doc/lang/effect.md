# Effects and unsafe

An _effect_ is something that a function does besides returning a value. Attributes promise that it
has none, and the compiler verifies this through all calls.

## Promises

| Attribute  | The function does not                                       |
| ---------- | ----------------------------------------------------------- |
| `pure`     | change memory of others, or do what the compiler cannot see |
| `no_alloc` | take memory from the heap                                   |
| `no_panic` | end the program                                             |

```rust
#[pure]
#[no_alloc]
#[no_panic]
fn mean(a: u32, b: u32) -> u32 {
    (a & b) +% ((a ^ b) >> 1)
}

#[test]
fn promises() {
    assert!(mean(4, 8) == 6);
}
```

A broken promise is an error at the attribute, and a note shows the call that breaks it:

```lem
#[pure] // error: `set` may change memory of others
fn set(x: &mut u32) { *x = 1; }
```

Nothing has to be written for other functions. The compiler finds their effects from their bodies.
More about `no_panic` in [Conditions](cond.md#no-panics).

## Functions of C

The compiler cannot look into a function of C, so it expects all effects. An attribute on its
declaration is a promise that you make, and that is trusted:

```rust
extern "C" {
    #[pure, no_alloc, no_panic]
    fn abs(x: i32) -> i32;
}

#[pure]
fn distance(a: i32, b: i32) -> i32 {
    #[unsafe(ffi)]
    abs(a - b)
}

#[test]
fn trusted() {
    assert!(distance(3, 10) == 7);
}
```

## Unsafe

Some operations cannot be verified. Each needs one of three capabilities:

| Capability | What needs it                                                                    |
| ---------- | -------------------------------------------------------------------------------- |
| `mem`      | reading and writing through a pointer, and `slice_of`, `slice_mut` and `text_of` |
| `ffi`      | calling a function of another language                                           |
| `asm`      | [`asm!`](asm.md)                                                                 |

`#[unsafe(...)]` allows it for the expression or the block behind it. The smaller this is, the less
has to be read with care:

```rust
#[test]
fn pointers() {
    let mut x = 5u32;
    let p = &mut x as *mut u32;

    #[unsafe(mem)]
    {
        *p += 1;
    }

    assert!(
        #[unsafe(mem)]
        *p == 6
    );
}
```

Several can be joined, as in `#[unsafe(mem, ffi)]`.

On a function, it means that the callers have to make sure of something. They need the same
capability then, and so does the body itself:

```rust
// The caller knows that `p` points to N numbers.
#[unsafe(mem)]
fn first(p: *const u32) -> u32 {
    #[unsafe(mem)]
    *p
}

#[test]
fn callers() {
    let a = [3u32, 4];

    assert!(
        #[unsafe(mem)]
        first(&a as *const u32)
            == 3
    );
}
```

All other rules hold in unsafe code, too: types, owners, borrows, and checks for overflows and
indices. The compiler relies on them: what a parameter with `&mut` refers to is only reached
through that parameter, and not through a pointer that lies somewhere in memory.

## Pointers

Making a pointer and moving it is safe, and only using it is not:

| Name                                 | Meaning                                                            |
| ------------------------------------ | ------------------------------------------------------------------ |
| `&x as *const T`, `&mut x as *mut T` | the address of `x`                                                 |
| `p.at(i)`                            | the address `i` elements behind `p`                                |
| `p.read()`                           | the value there, which is moved out. Needs `mem`.                  |
| `p.write(x)`                         | puts `x` there, without ending what was there before. Needs `mem`. |
| `p.peek()`, `p.poke(x)`              | the same for a device: none is left out or moved. Needs `mem`.     |
| `*p`                                 | the place itself. Needs `mem`.                                     |
| `slice_of(p, n)`, `slice_mut(p, n)`  | a slice of `n` elements. Needs `mem`.                              |
| `p as usize`                         | the address as a number                                            |

`read` and `write` are for memory that a type manages itself. The
[cookbook](cook.md#a-stack-on-the-heap) has a stack that does this. A `*mut T` becomes a `*const T`
by itself.

## Forbidding it

`#![forbid(unsafe)]` at the start of a file, or `forbid = unsafe` in `cask.lem`, turns all three
off. Nothing inside can turn them on again, not even a macro. See [Features](feat.md).
