// What the derives share. Each makes one expression of the fields of a struct, or of those of
// each variant, for which a pattern gives them the names a0, a1 and so on.

// Returns `field: name0` for all fields of a variant, as a pattern.
pub const fn names(x: Item, name: &str) -> Items {
    let mut all = quote {};

    for i in 0..x.count() {
        let f = ident(x.field(i).name());

        all = all + quote { $f: ${ident(name, i)} };
    }

    all
}

// Tuples of each length get their impls from this, when the first one of that length needs
// them. It is called with a name for the type of each part.
#[tuple]
macro tuples(all: [Expr]) -> Items {
    let mut types = quote {};
    let mut same = quote { true };
    let mut order = quote { Ordering::Same };
    let mut hash = quote { seed };
    let mut clone = quote {};
    let mut first = quote {};
    let mut shown = quote { to.write("(".bytes()) };

    for i in 0..all.len() {
        let t = all[i];
        let k = number(i);
        let l = number(all.len() - 1 - i);

        types = types + quote { $t };
        same = quote { $same && self.$k.equal(&other.$k) };
        order = quote {
            match self.$l.order(&other.$l) {
                Ordering::Same => $order,
                x => x,
            }
        };
        hash = quote { self.$k.hash($hash) };
        clone = clone + quote { self.$k.clone() };
        first = first + quote { $t::default() };
        shown = quote {
            {
                $shown;
                self.$k.debug(to);
            }
        };

        if i + 1 < all.len() {
            shown = quote {
                {
                    $shown;
                    to.write(", ".bytes());
                }
            };
        }
    }

    quote {
        impl Clone for ($types,) {
            fn clone(&self) -> Self {
                ($clone,)
            }
        }

        impl Default for ($types,) {
            fn default() -> Self {
                ($first,)
            }
        }

        impl Equal for ($types,) {
            fn equal(&self, other: &Self) -> bool {
                $same
            }
        }

        impl Order for ($types,) {
            fn order(&self, other: &Self) -> Ordering {
                $order
            }
        }

        impl Hash for ($types,) {
            fn hash(&self, seed: u64) -> u64 {
                $hash
            }
        }

        impl Debug for ($types,) {
            fn debug<W: Write>(&self, to: &mut W) {
                $shown;
                to.write(")".bytes());
            }
        }
    }
}
