# Macros and derives

A macro is a function that runs in the compiler. It takes trees, which are parts of a program, and
returns a new one. It is written in LEM and not in a language of its own: it has variables, loops
and calls, as a [`const fn`](const.md) does.

```rust
macro square(x: Expr) -> Expr {
    quote { { let v = $x; v * v } }
}

#[test]
fn squares() {
    let v = 5;

    assert!(square!(10 + 2) == 144 && square!(v + 1) == 36);
}
```

- `square!(...)` calls it. The arguments are trees and not values, so `10 + 2` is not computed yet.
- `quote { ... }` is a tree of the code in it. Only macros can quote.
- `$x` puts the tree `x` into it.
- The result takes the place of the call, and is checked there like any other code.

A tree is not text. `square!(10 + 2)` is a product of 12 with itself, and no parentheses are needed.

## The kinds of macros

| Kind       | Declaration                       | Use                             |
| ---------- | --------------------------------- | ------------------------------- |
| expression | `macro name(x: Expr) -> Expr`     | `name!(a)` in an expression     |
| items      | `macro name(x: Expr) -> Items`    | `name!(a);` between items       |
| attribute  | `macro name(item: Item) -> Items` | `#[name]` before an item        |
| derive     | `macro Name(item: Item) -> Items` | `#[derive(Name)]` before a type |

The types of trees:

| Type     | What it is                        | As a              |
| -------- | --------------------------------- | ----------------- |
| `Expr`   | an expression, a block, or a name | parameter, result |
| `Type`   | a type, such as `u32` or `&[T]`   | parameter         |
| `Item`   | a whole item, such as a struct    | parameter         |
| `[Expr]` | all arguments that are left       | last parameter    |
| `Items`  | any number of items               | result            |

Other values in a macro are normal ones: numbers, `bool`, texts, arrays, and structs of them.

A macro stands in a module, as other items do. `pub` makes it visible to others, and `use` works for
it.

## Quotations

| In a quotation | Meaning                               |
| -------------- | ------------------------------------- |
| `$x`           | the tree in the variable `x`          |
| `${ f(x) }`    | the tree that this expression returns |
| anything else  | itself                                |

A quotation can use the tree that another one made. So a loop can build a large tree:

```rust
macro repeat3(x: Expr) -> Expr {
    let mut all = quote { 0 };

    for _ in 0..3 {
        all = quote { $all + $x };
    }

    all
}

macro power4(x: Expr) -> Expr {
    let two = quote { square!($x) };

    quote { square!($two) }
}

macro square(x: Expr) -> Expr {
    quote { { let v = $x; v * v } }
}

#[test]
fn built() {
    assert!(repeat3!(5) == 15 && power4!(2) == 16);
}
```

`repeat3!(f())` calls `f` three times, since the tree is there three times. Put it into a variable
with `let`, as `square` does, to compute it once.

A quotation can stand wherever its kind fits. `$t` is a type behind `:`, and `$name` is a name
behind `struct`, `fn`, `impl` or a dot.

## Any number of arguments

A last parameter `[Expr]` takes the rest. It has `len()` and indices, like a slice:

```rust
macro largest(first: Expr, rest: [Expr]) -> Expr {
    let mut all = first;

    for i in 0..rest.len() {
        let next = rest[i];

        all = quote { { let a = $all; let b = $next; if a > b { a } else { b } } };
    }

    all
}

#[test]
fn many() {
    assert!(largest!(3) == 3 && largest!(3, 9, 4, 1) == 9);
}
```

## Types as arguments

```rust
macro zeros(t: Type, n: Expr) -> Expr {
    quote { [0 as $t; $n] }
}

#[test]
fn typed() {
    let a = zeros!(u16, 4);

    assert!(a.len() == 4 && a[3] == 0u16);
}
```

A macro gets the type as it is written. It cannot ask for its size or its fields; `size_of::<$t>()`
in a quotation is computed later, when the type is known.

## Macros for items

A macro that returns `Items` stands between items, and can declare anything:

```rust
macro unit(name: Expr, of: Type) -> Items {
    quote {
        #[derive(Copy)]
        struct $name { value: $of }

        impl $name {
            fn new(value: $of) -> Self { Self { value } }
            fn plus(self, other: $name) -> $name { $name::new(self.value + other.value) }
        }
    }
}

unit!(Meters, u32);
unit!(Seconds, f64);

#[test]
fn units() {
    assert!(Meters::new(2).plus(Meters::new(3)).value == 5);
    assert!(Seconds::new(0.5).value == 0.5);
}
```

`+` joins `Items`, so a loop can make one item for each argument:

```rust
trait Number {
    fn number(&self) -> usize;
}

macro numbers(all: [Expr]) -> Items {
    let mut out: Items = quote {};

    for i in 0..all.len() {
        let t = all[i];
        let n = number(i);

        out = out + quote { impl Number for $t { fn number(&self) -> usize { $n } } };
    }

    out
}

numbers!(u8, u16, u32);

#[test]
fn numbered() {
    assert!(1u8.number() == 0 && 1u32.number() == 2);
}
```

## Reflection

A macro that takes an `Item` can look into it:

| Function        | Result                                                      |
| --------------- | ----------------------------------------------------------- |
| `item.name()`   | the name of the item, as a text                             |
| `item.isenum()` | whether it is an enum                                       |
| `item.count()`  | the number of fields of a struct, or of variants of an enum |
| `item.field(i)` | field or variant number `i`                                 |

A field or a variant has functions, too:

| Function     | Result                                                            |
| ------------ | ----------------------------------------------------------------- |
| `f.name()`   | its name, as a text. In a struct without names, it is the number. |
| `f.type()`   | the type of a field, as a `Type`                                  |
| `f.count()`  | the number of values of a variant, and 0 for a field              |
| `f.field(i)` | value number `i` of a variant                                     |

These make trees from what a macro knows:

| Function    | Result                                       |
| ----------- | -------------------------------------------- |
| `text(s)`   | a text of the program, such as `"side"`      |
| `number(n)` | a number of the program, such as `3`         |
| `ident(s)`  | a name, such as `side`                       |
| `error(s)`  | no tree: the call is an error with this text |

An `Expr` that is a text in quotes can be read as well:

| Call         | Result                                                         |
| ------------ | -------------------------------------------------------------- |
| `x.istext()` | whether it is one                                              |
| `x.text()`   | what is in it, and an empty text if it is none                 |
| `text(a, b)` | a new one with both, so a macro can join texts before they run |

Note the difference between `text` and `ident`: with `f.name()` being `side`,
`self.${ident(f.name())}` reads the field, and `${text(f.name())}` is the text `"side"`.

## Attributes

`#[name]` calls the macro `name` with the item behind it. The result takes the place of the item, so
put `$item` into it to keep it:

```rust
macro counted(item: Item) -> Items {
    let name = ident(item.name());
    let n = number(item.count());

    quote {
        $item

        impl $name { const fn fields() -> usize { $n } }
    }
}

#[counted]
struct Point {
    x: i32,
    y: i32,
}

#[test]
fn fields() {
    assert!(Point::fields() == 2 && Point { x: 1, y: 2 }.y == 2);
}
```

Such an attribute has no arguments. The macro sees the attributes that stand behind it as a part of
the item, so the first one runs first. The names of the [attributes of LEM](attr.md) are taken.

## Derives

`#[derive(Name)]` calls the macro `Name` with the type behind it, and adds the result to the type,
which stays as it is. A derive mostly has the name of the trait that it implements. Both can be
there at once, since a macro is only ever called.

### Step by step

This derive writes a value as bytes. First comes the trait, with an `impl` for some native types:

```lem
trait Encode {
    // Writes self to `to` from position `at` on, and returns the position behind it.
    fn encode(&self, to: &mut [u8], at: usize) -> usize;
}

impl Encode for u8 {
    fn encode(&self, to: &mut [u8], at: usize) -> usize { to[at] = *self; at + 1 }
}
```

**1. Write one by hand.** Do this for a small type before any macro. It shows what the macro has to
make:

```lem
struct Pixel { x: u8, y: u16 }

impl Encode for Pixel {
    fn encode(&self, to: &mut [u8], at: usize) -> usize {
        let n = self.x.encode(to, at);

        self.y.encode(to, n)
    }
}
```

**2. Find what differs.** The name of the type, and one call for each field. Each call gets the
position that the one before it returns. So the body can be built from the inside: it begins as
`at`, and each field wraps it.

**3. Write the frame.** `ident` makes a name of the text that `name()` returns:

```lem
macro Encode(item: Item) -> Items {
    let name = ident(item.name());
    let body = quote { at };

    quote {
        impl Encode for $name {
            fn encode(&self, to: &mut [u8], at: usize) -> usize { $body }
        }
    }
}
```

**4. Go through the fields.** Each turn puts the body so far into a new one:

```lem
    let mut body = quote { at };

    for i in 0..item.count() {
        let field = ident(item.field(i).name());

        body = quote { { let n = $body; self.$field.encode(to, n) } };
    }
```

For `Pixel`, this is `{ let n = { let n = at; self.x.encode(to, n) }; self.y.encode(to, n) }`. The
blocks are in each other, so the two `n` do not meet. The optimizer leaves nothing of them.

**5. Think of enums.** `item.field(i)` is a variant there, which has no value to call. This one
writes the number of the variant first, and then its value. It takes variants with one value or
none, and says so if there are more:

```lem
        let variant = ident(item.field(i).name());
        let tag = number(i);

        if item.field(i).count() == 0 {
            body = quote { if let $variant = self { ($tag as u8).encode(to, at) } else { $body } };
        }
```

**6. Put it together,** and test it with a struct, an enum, and a type without fields:

```rust
trait Encode {
    // Writes self to `to` from position `at` on, and returns the position behind it.
    fn encode(&self, to: &mut [u8], at: usize) -> usize;
}

impl Encode for u8 {
    fn encode(&self, to: &mut [u8], at: usize) -> usize {
        to[at] = *self;
        at + 1
    }
}

impl Encode for u16 {
    fn encode(&self, to: &mut [u8], at: usize) -> usize {
        let n = (*self as u8).encode(to, at);

        ((*self >> 8) as u8).encode(to, n)
    }
}

macro Encode(item: Item) -> Items {
    let name = ident(item.name());
    let mut body = quote { at };

    if item.isenum() && item.count() > 256 {
        error("the number of a variant is one byte");
    }

    for i in 0..item.count() {
        let part = ident(item.field(i).name());
        let tag = number(i);

        if !item.isenum() {
            body = quote { { let n = $body; self.$part.encode(to, n) } };
        } else if item.field(i).count() == 0 {
            body = quote { if let $part = self { ($tag as u8).encode(to, at) } else { $body } };
        } else if item.field(i).count() == 1 {
            body = quote {
                if let $part(x) = self {
                    let n = ($tag as u8).encode(to, at);

                    x.encode(to, n)
                } else {
                    $body
                }
            };
        } else {
            error("a variant has at most one value here");
        }
    }

    quote {
        impl Encode for $name {
            fn encode(&self, to: &mut [u8], at: usize) -> usize { $body }
        }
    }
}

#[derive(Encode)]
struct Pixel {
    x: u8,
    y: u16,
}

#[derive(Encode)]
enum Event {
    Nothing,
    Click(Pixel),
    Key(u8),
}

#[derive(Encode)]
struct Empty;

#[test]
fn encoded() {
    let mut to = [0u8; 8];

    assert!(Event::Click(Pixel { x: 7, y: 0x0201 }).encode(&mut to, 0) == 4);
    assert!(to[0] == 1 && to[1] == 7 && to[2] == 1 && to[3] == 2);
    assert!(Event::Nothing.encode(&mut to, 4) == 5 && to[4] == 0);
    assert!(Empty.encode(&mut to, 5) == 5);
}
```

A field whose type has no `Encode` is an error at the call `.encode`, with a note that names the
derive. So the macro does not have to look at the types.

### The derives of core

`Clone`, `Equal`, `Order`, `Default`, `Hash` and `Debug` are such macros, in LEM. The
[table](struct.md#derives) says what each one does. `Copy` is known to the compiler, since it
changes what a move is.

A macro of your own with the same name wins, as all names do over those of `core`.

## Hygiene

Names in a macro and names of its caller do not meet by accident:

```rust
macro twice(x: Expr) -> Expr {
    quote { { let v = 2; v * $x } }
}

#[test]
fn apart() {
    let v = 10;

    assert!(twice!(v) == 20);
}
```

There are two variables `v`, and each part of the tree knows which one it means:

| A name                  | Means                                                                       |
| ----------------------- | --------------------------------------------------------------------------- |
| in an argument, as `$x` | what it means for the caller                                                |
| in a quotation          | what it means in the macro: its module, and the variables of its quotations |
| from `ident(...)`       | what it means for the caller, as if it were written there                   |

So a macro cannot see a variable of the caller that it did not get, and does not hide one:

```lem
macro hidden() -> Expr { quote { secret } } // error: there is no `secret` here

fn caller() { let secret = 1; hidden!(); }
```

All quotations of one call belong together: a `let` in one is seen in another that is put behind it.
Two calls do not see each other's variables.

This is about variables. A macro for items declares the names that it says, or else nobody could use
them.

## Errors in macros

- `error("text")` ends the macro, and is an error at its call. Say what is expected, not only what
  is wrong.
- A macro that panics, or leaves an array, is an error with the place in the macro.
- An error in the code that a macro made shows the place in the quotation. A note says "in this call
  of the macro", with the place of the call.

To find a mistake, put a part of the quotation into a normal function first. `lem check -m FILE`
prints the code after all macros.

## Limits

- **Trees, not types.** Macros run before types are known. `f.type()` is what was written, such as
  `Index`, and not what it stands for.
- **One item.** A derive sees its own type, and cannot ask for others or for their traits. It writes
  calls instead, and the compiler finds out whether they work.
- **No input.** A macro cannot read files, the time or the environment. So it always returns the
  same tree, and the [cache](../tool/cache.md) can rely on it.
- **An end.** A run has 50 million steps and 64 MB, as [constants](const.md#limits) have. Macros
  call each other up to 64 levels deep.
- **Features stay.** Code of a macro has to follow the [features](feat.md) of the scope where it is
  called. What is forbidden there is an error.
- **Order.** An attribute or a derive that needs what another macro declares works, as only names
  are looked up later. But no macro can look into an item that another one made.

## Which one to take

| You want to                                  | Take                             |
| -------------------------------------------- | -------------------------------- |
| compute a value                              | a [`const fn`](const.md)         |
| work with several types                      | a [generic function](generic.md) |
| not compute an argument, or repeat code      | a macro for expressions          |
| declare many similar things                  | a macro for items                |
| write an `impl` that follows from the fields | a derive                         |
| add something to a type or a function        | an attribute                     |

The first two give better errors, so begin there.
