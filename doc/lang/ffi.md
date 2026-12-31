# C and other languages

## Calling C

`extern "C"` declares functions of C, and `#[unsafe(ffi)]` allows a call:

```rust
extern "C" {
    fn strlen(text: *const u8) -> usize;
    fn getpid() -> i32;
}

#[test]
fn calls() {
    let n = #[unsafe(ffi)]
    strlen("hello\0" as *const u8);

    assert!(
        n == 5
            && #[unsafe(ffi)]
            getpid()
                > 0
    );
}
```

- Such a function takes and returns numbers, `bool`, pointers, references and functions. Give a
  struct by its address.
- `...` at the end of the parameters is for functions such as `printf`, which take any number of
  arguments.
- The compiler believes the declaration. A wrong type is a mistake that nobody finds.
- It also believes promises such as [`#[pure]`](effect.md#functions-of-c) on it.
- `#[name("x")]` calls it `x` for the linker, and something else in LEM.

A `static` there is a variable of C, without a value. C can change it at any time, so each use needs
`#[unsafe(ffi)]`, and reads it again:

```rust
extern "C" {
    static environ: *const *const u8;
}

#[test]
fn has_environment() {
    let all = #[unsafe(ffi)]
    environ;

    assert!(all as usize != 0);
}
```

"C" is the only language here. Others, such as Rust, C++ or Zig, can declare functions in this way,
too.

## Types

| LEM                           | C                                              |
| ----------------------------- | ---------------------------------------------- |
| `i8` to `i64`, `u8` to `u64`  | `int8_t` to `int64_t`, `uint8_t` to `uint64_t` |
| `i32`                         | `int`                                          |
| `usize`, `isize`              | `size_t`, `ptrdiff_t`                          |
| `f32`, `f64`                  | `float`, `double`                              |
| `bool`                        | `bool`                                         |
| `*const T`, `*mut T`          | `const T *`, `T *`                             |
| `*const u8`                   | `const char *`, for a text that ends with `\0` |
| `&T`, `&mut T`                | a pointer that is never null                   |
| `Option<&T>`, `Option<fn(T)>` | one that can be null, which is `None`          |
| `fn(T) -> U`                  | `U (*) (T)`                                    |
| a struct with `#[repr(c)]`    | the same struct                                |

`long` is an `isize` on all systems but Windows, where it is an `i32`. A slice or a `&str` is two
values, a pointer and a length, and has no type in C. Give both:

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

A struct that C sees needs `#[repr(c)]`. Without it, its fields have the order with the least
padding:

```rust
#[repr(c)]
struct Div {
    quot: i32,
    rem: i32,
}

#[repr(c)]
struct Time {
    seconds: i64,
    nanos: i64,
}

extern "C" {
    fn clock_gettime(clock: i32, to: *mut Time) -> i32;
}

#[test]
fn now() {
    let mut t = Time {
        seconds: 0,
        nanos: 0,
    };

    assert!(
        #[unsafe(ffi)]
        clock_gettime(0, &mut t as *mut Time)
            == 0
    );
    assert!(t.seconds > 0 && __size::<Div>() == 8);
}
```

## Memory

The cask [`alloc`](alloc.md) has all that most programs need. What C itself gives has no owner in
LEM. Put it into a struct with `impl Drop`, and let only its functions touch the pointer:

```rust
extern "C" {
    fn malloc(size: usize) -> *mut u8;
    fn free(at: *mut u8);
}

struct Bytes {
    at: *mut u8,
    len: usize,
}

impl Bytes {
    fn new(len: usize) -> Self {
        let at = #[unsafe(ffi)]
        malloc(len);

        assert!(at as usize != 0 || len == 0);

        for i in 0..len {
            #[unsafe(mem)]
            at.at(i).write(0);
        }

        Self { at, len }
    }

    fn all(&mut self) -> &mut [u8] {
        #[unsafe(mem)]
        __slice_mut(self.at, self.len)
    }
}

impl Drop for Bytes {
    fn drop(&mut self) {
        #[unsafe(ffi)]
        free(self.at);
    }
}

#[test]
fn owned() {
    let mut b = Bytes::new(100);

    b.all()[99] = 7;

    assert!(b.all()[99] == 7 && b.all().len() == 100);
}
```

## Libraries

A program is linked with the library for C, if its [target](../tool/target.md) has one. Name others
in `cask.lem`:

```ini
[build]
link = z m
```

This is `-lz -lm` for the linker.

## From C

`#[expose]` keeps the name of a function, so that others can call it. It has no parameters in `<>`:

```rust
#[expose]
fn lem_add(a: i32, b: i32) -> i32 {
    a +% b
}

#[test]
fn exposed() {
    assert!(lem_add(2, 3) == 5);
}
```

```sh
lem build -b lib        # an archive; -b dyn makes a shared library, -b obj an object file
```

In C, declare it as usual:

```c
int32_t lem_add (int32_t a, int32_t b);
```

A panic in it ends the whole program. Use [`#[no_panic]`](cond.md#no-panics) for a proof that it has
none.
