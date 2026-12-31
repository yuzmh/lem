// Numbers that stand for values, for tables and sets.

use core::utf8;
use derive::names;

// Mixes a value into `seed`: the hash of a value of several parts goes through them in turn.
pub trait Hash {
    fn hash(&self, seed: u64) -> u64;
}

impl Hash for scalar {
    const fn hash(&self, seed: u64) -> u64 {
        mix(seed, __bits(*self))
    }
}

impl Hash for u128 {
    const fn hash(&self, seed: u64) -> u64 {
        mix(mix(seed, *self as u64), (*self >> 64) as u64)
    }
}

impl Hash for i128 {
    const fn hash(&self, seed: u64) -> u64 {
        (*self as u128).hash(seed)
    }
}

impl Hash for list {
    const fn hash(&self, seed: u64) -> u64 {
        let mut all = mix(seed, self.len() as u64);

        for x in self {
            all = x.hash(all);
        }

        all
    }
}

impl Hash for str {
    const fn hash(&self, seed: u64) -> u64 {
        let data = self.bytes();
        let n = data.len();
        // The length tells zeros at the end apart.
        let mut all = seed ^ (n as u64) *% 0x9e3779b97f4a7c15;
        let mut last = 0u64;

        if n >= 8 {
            let mut at = 0usize;

            // Whole words, and then the last eight bytes, which may overlap them.
            while n - at > 8 {
                all = fold(all, utf8::word(data, at));
                at += 8;
            }

            last = utf8::word(data, n - 8);
        } else {
            for i in 0..n {
                last = last | (data[i] as u64) << (8 * i) as u32;
            }
        }

        mix(all, last)
    }
}

// A cheap step for each word of a long key; `mix` at the end spreads all bits.
const fn fold(all: u64, word: u64) -> u64 {
    let x = (all ^ word) *% 0x9e3779b97f4a7c15;

    x ^ x >> 29
}

// The end of SplitMix64: each bit of both numbers changes about half of the result. It has no
// product of 128 bits, which processors of 32 bits would need a library for.
pub const fn mix(seed: u64, n: u64) -> u64 {
    let mut x = (seed +% 0x9e3779b97f4a7c15) ^ n;

    x = (x ^ x >> 30) *% 0xbf58476d1ce4e5b9;
    x = (x ^ x >> 27) *% 0x94d049bb133111eb;
    x ^ x >> 31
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

            for k in 0..x.count() {
                inner = quote { ${ident("a", k)}.hash($inner) };
            }

            arms = arms + quote { Self::$name { ${names(x, "a")} } => $inner };
        }
    }

    if item.isenum() {
        if arms.count() > 0 {
            all = quote {
                match self {
                    $arms
                    _ => first,
                }
            };
        } else {
            all = quote { first };
        }

        all = quote {
            {
                let first = mix(seed, __tag(self) as u64);

                $all
            }
        };
    }

    quote {
        impl Hash for ${item.type()} {
            fn hash(&self, seed: u64) -> u64 {
                $all
            }
        }
    }
}
