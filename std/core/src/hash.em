// Numbers that stand for values.

pub trait Hash { fn hash(&self, seed: u64) -> u64; }

use derive::names;

impl Hash for scalar {
    const fn hash(&self, seed: u64) -> u64 { mix(seed, bits(*self)) }
}

impl Hash for list {
    const fn hash(&self, seed: u64) -> u64 {
        let mut all = mix(seed, self.len() as u64);

        for x in self { all = x.hash(all); }

        all
    }
}

impl Hash for str {
    const fn hash(&self, seed: u64) -> u64 { self.bytes().hash(seed) }
}

// Mixes a number into a hash. Both count, and so does which one is which.
pub const fn mix(seed: u64, n: u64) -> u64 {
    let x = ((seed +% 0x9e3779b97f4a7c15) *% 0xff51afd7ed558ccd ^ n) *% 0xc4ceb9fe1a85ec53;

    x ^ x >> 32
}

pub macro Hash(item: Item) -> Items {
    let mut arms = quote {};
    let mut all = quote { seed };

    for i in 0..item.count() {
        let x = item.field(i);
        let name = ident(x.name());

        if !item.isenum() {
            all = quote { self.$name.hash($all) };
        } else if x.count() > 0 {
            let mut inner = quote { first };

            for k in 0..x.count() { inner = quote { ${ident("a", k)}.hash($inner) }; }

            arms = arms + quote { Self::$name { ${names(x, "a")} } => $inner };
        }
    }

    if item.isenum() {
        all = if arms.count() == 0 { quote { first } } else { quote { match self { $arms _ => first } } };
        all = quote { { let first = mix(seed, tag(self) as u64); $all } };
    }

    quote { impl Hash for ${item.type()} { fn hash(&self, seed: u64) -> u64 { $all } } }
}
