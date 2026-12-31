# Calling C

On this page: calling functions of C, giving C functions of Melo, and libraries.

## Melo calls C

`extern "C"` declares functions of C. A call needs `#[unsafe(ffi)]`.

```rust
extern "C" {
    fn strlen(text: *const u8) -> usize;
}

#[test]
fn length() {
    let n = #[unsafe(ffi)]
    strlen("hello\0" as *const u8);

    assert!(n == 5);
}
```

A text of Melo has no zero at the end, so put `\0` into it, and convert it to a pointer.

The compiler believes the declaration. A wrong type is a mistake that nobody finds. `...` at the
end of the parameters is for functions like `printf`, and `#[name("x")]` calls the function `x`
while Melo calls it by another name.

## Types

| Melo                         | C                                              |
| ---------------------------- | ---------------------------------------------- |
| `i8` to `i64`, `u8` to `u64` | `int8_t` to `int64_t`, `uint8_t` to `uint64_t` |
| `i32`                        | `int`                                          |
| `usize`, `isize`             | `size_t`, `ptrdiff_t`                          |
| `f32`, `f64`                 | `float`, `double`                              |
| `bool`                       | `bool`                                         |
| `*const T`, `*mut T`         | `const T *`, `T *`                             |
| `&T`, `&mut T`               | a pointer that is never null                   |
| `Option<&T>`, `Option<fn()>` | a pointer that may be null, which is `None`    |
| `fn(T) -> U`                 | `U (*) (T)`                                    |
| struct with `#[repr(c)]`     | the same struct                                |

`long` of C is `isize` on all systems but Windows, where it is `i32`. A slice and a `&str` are two
values, so give both:

```rust
extern "C" {
    fn write(file: i32, bytes: *const u8, size: usize) -> isize;
}

fn print(text: &str) {
    #[unsafe(ffi)]
    write(1, text as *const u8, text.len());
}

fn main() {
    print("Hello\n");
}
```

## Structs

A struct that C sees needs `#[repr(c)]`; see [layout](layout.md).

```rust
#[repr(c)]
struct Time {
    seconds: i64,
    nanos: i64,
}

#[when(unix)]
extern "C" {
    fn clock_gettime(clock: i32, to: *mut Time) -> i32;
}

#[when(unix)]
#[test]
fn now() {
    let mut t = Time { seconds: 0, nanos: 0 };

    assert!(
        #[unsafe(ffi)]
        clock_gettime(0, &mut t as *mut Time)
            == 0
    );
    assert!(t.seconds > 0);
}
```

## Variables of C

A `static` in `extern` has no value. C can change it at any time, so each read needs
`#[unsafe(ffi)]`. Systems like Unix have this one:

```rust
#[when(unix)]
extern "C" {
    static environ: *const *const u8;
}

#[when(unix)]
#[test]
fn has_environment() {
    let all = #[unsafe(ffi)]
    environ;

    assert!(all as usize != 0);
}
```

## Memory of C

What C returns has no owner in Melo. Put it into a struct with [`Drop`](drop.md), and let only its
functions touch the pointer. Most programs need not do this: [`alloc`](../cask/index.md) has lists
and texts.

```rust
extern "C" {
    fn malloc(size: usize) -> *mut u8;
    fn free(at: *mut u8);
}

struct Block(*mut u8);

impl Block {
    fn new(len: usize) -> Self {
        Block(
            #[unsafe(ffi)]
            malloc(len),
        )
    }
}

impl Drop for Block {
    fn drop(&mut self) {
        #[unsafe(ffi)]
        free(self.0);
    }
}

fn main() {
    let b = Block::new(100);
}
```

## Libraries

The program is linked with the library for C, if its [target](../tool/target.md) has one. Name
others in `cask.melo`; `link = z m` is `-lz -lm`.

```ini
[build]
link = z m
```

## C calls Melo

`#[expose]` keeps the name of a function so that C can call it. It cannot have parameters in `<>`.

```rust
#[expose]
fn melo_add(a: i32, b: i32) -> i32 {
    a +% b
}

#[test]
fn exposed() {
    assert!(melo_add(2, 3) == 5);
}
```

```sh
melo build -b lib        # an archive; -b dyn is a shared library, -b obj an object file
```

In C, declare `int32_t melo_add (int32_t a, int32_t b);`. A panic in it ends the whole program, so
[`#[no_panic]`](proofs.md) is a good idea.

`"C"` is the only language here. Others that speak C, such as Rust or Zig, can be called the same
way.

The tour is done. Go on with the [standard casks](../cask/index.md) or the
[cookbook](../cook/index.md).
