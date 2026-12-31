# A derive of your own

This recipe writes a [derive](../tour/derives.md) that turns a value into bytes, one small step at a
time.

First comes the trait, with an `impl` for some native types:

```text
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

```text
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

```text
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

```text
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

```text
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


## What to take from it

Write one `impl` by hand, find the parts that differ between types, and let the macro make exactly
those. See [Macros](../tour/macros.md) and [Derives](../tour/derives.md).
