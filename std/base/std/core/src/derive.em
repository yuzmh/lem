// What the derives share, and the impls for tuples.

// Returns `field: name0, ...` for all fields of a variant, as a pattern.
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
        let last = number(all.len() - 1 - i);
        let comma = text(if i == 0 { "" } else { ", " });

        types = types + quote { $t };
        same = quote { $same && self.$k.equal(&other.$k) };
        order = quote {
            match self.$last.order(&other.$last) {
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
                to.write($comma.bytes());
                self.$k.debug(to)
            }
        };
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
