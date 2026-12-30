// Numbers that stand for values, for tables and sets.

use derive::names;
use mem::{bits, tag};

// Mixes a value into `seed`: the hash of a value of several parts goes through them in turn.
pub trait Hash {
    fn hash(&self, seed: u64) -> u64;
}

impl Hash for scalar {
    const fn hash(&self, seed: u64) -> u64 {
        mix(seed, bits(*self))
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
        let mut all = seed;
        let mut at = 0usize;

        // Sixteen bytes for each mix.
        while n - at > 16 {
            all = mix(all ^ word(data, at, 8) *% 0xa0761d6478bd642f, word(data, at + 8, 8));
            at += 16;
        }

        // What is left, and the length, which tells zeros at the end apart.
        let rest = n - at;
        let low = word(data, at, rest.min(8));
        let high = word(data, at + rest.min(8), rest - rest.min(8));

        mix(all ^ low *% 0xa0761d6478bd642f ^ n as u64, high)
    }
}

// Up to eight bytes from `at` on, the first one lowest.
#[pre(n <= 8 && at <= data.len() && n <= data.len() - at)]
const fn word(data: &[u8], at: usize, n: usize) -> u64 {
    let mut x = 0u64;

    for i in 0..n {
        x = x | (data[at + i] as u64) << (i as u32 * 8 & 63);
    }

    x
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
                let first = mix(seed, tag(self) as u64);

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
