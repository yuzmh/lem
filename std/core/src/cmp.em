// How two values compare.

use derive::names;

// The result of `<=>`. The first variant is for less, and the last for greater.
#[bare]
#[derive(Copy, Debug)]
pub enum Ordering {
    Less,
    Same,
    Greater,
}

impl Ordering {
    pub const fn rev(self) -> Ordering {
        match self {
            Less => Greater,
            Same => Same,
            Greater => Less,
        }
    }

    // Returns `next` if this is `Same`.
    pub const fn then(self, next: Ordering) -> Ordering {
        if self == Same {
            next
        } else {
            self
        }
    }
}

// `==` and `!=`. An impl can take another type, as `Str` does with a `&str`.
#[op(eq)]
#[open]
pub trait Equal {
    fn equal(&self, other: &Self) -> bool;
}

// All of `<`, `<=`, `>`, `>=` and `<=>`, and `==` for types without `Equal`.
#[op(cmp)]
#[open]
pub trait Order {
    fn order(&self, other: &Self) -> Ordering;
}

impl Equal for scalar {
    const fn equal(&self, other: &Self) -> bool {
        *self == *other
    }
}

impl Order for scalar {
    const fn order(&self, other: &Self) -> Ordering {
        *self <=> *other
    }
}

// What `__plain` tells of the elements.
const fn plain<T>(all: &[T]) -> u32 {
    __plain::<T>()
}

// How the bytes of the first `n` elements differ.
#[inline]
const fn differ<T>(a: &[T], b: &[T], n: usize) -> i32 {
    #[unsafe(mem)]
    __compare(
        a as *const T as *const u8,
        b as *const T as *const u8,
        n *% __size::<T>(),
    )
}

impl Equal for list {
    const fn equal(&self, other: &Self) -> bool {
        if self.len() != other.len() {
            return false;
        }

        if plain(self) > 0 {
            return differ(self, other, self.len()) == 0;
        }

        for i in 0..self.len() {
            if !self[i].equal(&other[i]) {
                return false;
            }
        }

        true
    }
}

impl Order for list {
    const fn order(&self, other: &Self) -> Ordering {
        let n = min(self.len(), other.len());

        if plain(self) == 2 {
            let one = differ(self, other, n);

            return if one == 0 { self.len() <=> other.len() } else { one <=> 0 };
        }

        for i in 0..n {
            let one = self[i].order(&other[i]);

            if one != Same {
                return one;
            }
        }

        self.len() <=> other.len()
    }
}

impl Equal for str {
    const fn equal(&self, other: &str) -> bool {
        self.bytes().equal(other.bytes())
    }
}

impl Order for str {
    const fn order(&self, other: &str) -> Ordering {
        self.bytes().order(other.bytes())
    }
}

// The smaller of two values, and the first one if they are the same.
pub const fn min<T>(a: T, b: T) -> T {
    if b < a {
        b
    } else {
        a
    }
}

// The larger of two values, and the second one if they are the same.
pub const fn max<T>(a: T, b: T) -> T {
    if b < a {
        a
    } else {
        b
    }
}

pub macro Equal(item: Item) -> Items {
    let mut arms = quote {};
    let mut all = quote { true };

    for i in 0..item.count() {
        let x = item.field(i);
        let name = ident(x.name());

        if !item.isenum() {
            all = quote { $all && self.$name.equal(&other.$name) };
        } else if x.count() > 0 {
            let mut same = quote { true };

            for k in 0..x.count() {
                same = quote { $same && ${ident("a", k)}.equal(${ident("b", k)}) };
            }

            arms = arms
                + quote {
                    Self::$name { ${names(x, "a")} } => match other {
                        Self::$name { ${names(x, "b")} } => $same,
                        _ => false,
                    }
                };
        }
    }

    if item.isenum() {
        all = quote { __tag(self) == __tag(other) };

        // Without values, the numbers of the variants are all there is.
        if arms.count() > 0 {
            all = quote {
                $all && match self {
                    $arms
                    _ => true,
                }
            };
        }
    }

    quote {
        impl Equal for ${item.type()} {
            fn equal(&self, other: &Self) -> bool {
                $all
            }
        }
    }
}

pub macro Order(item: Item) -> Items {
    let mut arms = quote {};
    let mut all = quote { Ordering::Same };

    // The last field is the inner one, so that the first one counts most.
    for j in 0..item.count() {
        let x = item.field(item.count() - 1 - j);
        let name = ident(x.name());

        if !item.isenum() {
            all = quote {
                match self.$name.order(&other.$name) {
                    Ordering::Same => $all,
                    x => x,
                }
            };
        } else if x.count() > 0 {
            let mut inner = quote { Ordering::Same };

            for l in 0..x.count() {
                let k = x.count() - 1 - l;

                inner = quote {
                    match ${ident("a", k)}.order(${ident("b", k)}) {
                        Ordering::Same => $inner,
                        x => x,
                    }
                };
            }

            arms = arms
                + quote {
                    Self::$name { ${names(x, "a")} } => match other {
                        Self::$name { ${names(x, "b")} } => $inner,
                        _ => __tag(self) <=> __tag(other),
                    }
                };
        }
    }

    if item.isenum() {
        all = quote { __tag(self) <=> __tag(other) };

        if arms.count() > 0 {
            all = quote {
                match self {
                    $arms
                    _ => $all,
                }
            };
        }
    }

    quote {
        impl Order for ${item.type()} {
            fn order(&self, other: &Self) -> Ordering {
                $all
            }
        }
    }
}
