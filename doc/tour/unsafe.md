# Unsafe code

On this page: operations that the compiler cannot verify, and how to allow them.

## The word unsafe

Some operations cannot be checked, and only stand behind the word `unsafe`:

- reading and writing through a pointer, and `__slice` and alike
- calling a function of [C](ffi.md) or another language, or using its variables
- using a [`static mut`](consts.md)
- [assembly](asm.md)
- calling an unsafe function

`unsafe` stands before a block, or directly before an expression. What begins with a brace or with
`if`, `match` or a loop ends with its last brace. Anything else goes as far as a value does: in
`unsafe *p + *q`, both are allowed. Keep it as small as possible, since that is the part that needs
careful reading.

```rust
#[test]
fn pointer() {
    let mut x = 5u32;
    let p = &mut x as *mut u32;

    unsafe {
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

    println!("{p}"); // error: reading through a pointer needs `unsafe`
}
```

## Unsafe functions

`unsafe` before `fn` means that the caller must make sure of something, and has to write `unsafe`,
too. The body is not unsafe by itself.

```rust
// The caller says that `p` points to a number.
unsafe fn read(p: *const u32) -> u32 {
    unsafe *p
}

#[test]
fn reads() {
    let a = 3u32;

    assert!(unsafe read(&a as *const u32) == 3);
}
```

`unsafe impl` is for a trait that is a promise, such as [`Send`](atomics.md).

## What stays checked

Types, owners, borrows, overflow and indices are checked in unsafe code too. The compiler relies on
them: the memory behind a `&mut` is only reached through that parameter, never through a stray
pointer.

## Pointers

| Expression                           | What it does                                                  |
| ------------------------------------ | ------------------------------------------------------------- |
| `&x as *const T`, `&mut x as *mut T` | the address of `x`                                            |
| `p.at(i)`                            | the address `i` elements further                              |
| `*p`                                 | the place itself. Needs `unsafe`.                             |
| `p.read()`                           | moves the value out. Needs `unsafe`.                          |
| `p.write(x)`                         | puts `x` there, without ending the old value. Needs `unsafe`. |
| `__peek(p)`, `__poke(p, x)`          | the same for devices, never left out. Needs `unsafe`.         |
| `__slice(p, n)`, `__slice_mut(p, n)` | a slice of `n` elements. Needs `unsafe`.                      |
| `p as usize`                         | the address as a number                                       |

`read` and `write` are for memory that a type manages itself. The
[cookbook](../cook/stack.md) builds a stack with them.

## Forbidding it

`#[forbid(unsafe)]` before an item says that there is no unsafe code in it, and `#![forbid(unsafe)]`
says so for the file, module or block around it. Nothing inside can allow it again, and it holds for
the code of macros that are called there, too:

```melo
#![forbid(unsafe)]

fn first(all: &[u32]) -> u32 {
    unsafe *(all as *const u32) // error: `unsafe` is forbidden here
}

fn main() {}
```

For a whole cask, write `forbid = unsafe` in [`cask.melo`](../ref/cask.md). What other casks have
inside is their matter.

Next: [Forbid and enable](features.md).
