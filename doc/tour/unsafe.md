# Unsafe code

On this page: operations that the compiler cannot verify, and how to allow exactly one kind of them.

## Three capabilities

Some operations cannot be checked. Each needs a _capability_, and `#[unsafe(...)]` allows it.

| Capability | Needed for                                                 |
| ---------- | ---------------------------------------------------------- |
| `mem`      | reading and writing through a pointer, `__slice` and alike |
| `ffi`      | calling a function of C or another language                |
| `asm`      | [assembly](asm.md)                                         |

The attribute stands before an expression or a block. Keep it as small as possible: that is the part
that needs careful reading.

```rust
#[test]
fn pointer() {
    let mut x = 5u32;
    let p = &mut x as *mut u32;

    #[unsafe(mem)]
    {
        *p += 1;
    }

    assert!(x == 6);
}
```

`*const T` and `*mut T` are pointers: addresses without any check. Making one is safe; using it is
not:

```melo
fn main() {
    let x = 1u32;
    let p = &x as *const u32;

    println!(*p); // error: reading through a pointer needs `#[unsafe(mem)]`
}
```

## Unsafe functions

`#[unsafe(mem)]` on a function means that the caller must make sure of something. The caller needs
the same capability, and so does the body.

```rust
// The caller says that `p` points to a number.
#[unsafe(mem)]
fn read(p: *const u32) -> u32 {
    #[unsafe(mem)]
    *p
}

#[test]
fn reads() {
    let a = 3u32;

    assert!(
        #[unsafe(mem)]
        read(&a as *const u32)
            == 3
    );
}
```

Join several as `#[unsafe(mem, ffi)]`.

## What stays checked

Types, owners, borrows, overflow and indices are checked in unsafe code too. The compiler relies on
them: the memory behind a `&mut` is only reached through that parameter, never through a stray
pointer.

## Pointers

| Expression                           | What it does                                               |
| ------------------------------------ | ---------------------------------------------------------- |
| `&x as *const T`, `&mut x as *mut T` | the address of `x`                                         |
| `p.at(i)`                            | the address `i` elements further                           |
| `*p`                                 | the place itself. Needs `mem`.                             |
| `p.read()`                           | moves the value out. Needs `mem`.                          |
| `p.write(x)`                         | puts `x` there, without ending the old value. Needs `mem`. |
| `__peek(p)`, `__poke(p, x)`          | the same for devices, never left out. Needs `mem`.         |
| `__slice(p, n)`, `__slice_mut(p, n)` | a slice of `n` elements. Needs `mem`.                      |
| `p as usize`                         | the address as a number                                    |

`read` and `write` are for memory that a type manages itself. The
[cookbook](../cook/stack.md) builds a stack with them.

## Forbidding it

`#![forbid(unsafe)]` at the top of a file, or `forbid = unsafe` in `cask.melo`, turns all three off,
also for macros. See [features](features.md).

Next: [Features](features.md).
