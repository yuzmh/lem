// Copies of values, and values to begin with.

use derive::names;

// Values of this type are copied, and not moved. Only a derive gives it.
#[copy]
pub trait Copy {}

// What other threads can have, and see through a reference. A type has it if all its parts have it.
// Raw pointers and objects do not, so what has one needs an impl: it promises that this is right if
// the types in its `<>` have it too.
#[send]
pub trait Send {}

pub trait Clone {
    fn clone(&self) -> Self;
}

// A copy of `x`, also if a T is a reference: `x.clone()` would copy what is behind it.
#[inline]
pub const fn of<T: Clone>(x: &T) -> T {
    T::clone(x)
}

pub trait Default {
    fn default() -> Self;
}

impl Clone for copy {
    const fn clone(&self) -> Self {
        *self
    }
}

impl Default for [T; N] {
    const fn default() -> Self {
        [T::default(); N]
    }
}

impl Default for int {
    const fn default() -> Self {
        0
    }
}

impl Default for float {
    const fn default() -> Self {
        0.0
    }
}

impl Default for bool {
    const fn default() -> Self {
        false
    }
}

pub macro Clone(item: Item) -> Items {
    let mut arms = quote {};
    let mut all = quote {};

    for i in 0..item.count() {
        let x = item.field(i);
        let name = ident(x.name());

        if item.isenum() {
            let mut values = quote {};

            for k in 0..x.count() {
                values = values + quote { ${ident(x.field(k).name())}: core::clone::of(${ident("a", k)}) };
            }

            arms = arms
                + if x.count() == 0 {
                    quote { Self::$name => Self::$name }
                } else {
                    quote { Self::$name { ${names(x, "a")} } => Self::$name { $values } }
                };
        } else {
            all = all + quote { $name: core::clone::of(&self.$name) };
        }
    }

    let body = if item.isenum() {
        quote {
            match self {
                $arms
            }
        }
    } else {
        quote { Self { $all } }
    };

    quote {
        impl Clone for ${item.type()} {
            fn clone(&self) -> Self {
                $body
            }
        }
    }
}

pub macro Default(item: Item) -> Items {
    let mut all = quote {};
    let mut from = item;
    let mut path = quote { Self };

    if item.isenum() {
        // The first variant is the one to begin with.
        if item.count() == 0 {
            error("an enum without variants has no value");
        }

        from = item.field(0);
        path = quote { Self::${ident(from.name())} };
    }

    for i in 0..from.count() {
        let f = from.field(i);

        all = all + quote { ${ident(f.name())}: ${f.type()}::default() };
    }

    let body = if from.count() == 0 {
        path
    } else {
        quote { $path { $all } }
    };

    quote {
        impl Default for ${item.type()} {
            fn default() -> Self {
                $body
            }
        }
    }
}
