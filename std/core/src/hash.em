// Numbers that stand for values.

use derive::names;

pub trait Hash {
    fn hash(&self, seed: u64) -> u64;
}

impl Hash for scalar {
    const fn hash(&self, seed: u64) -> u64 {
        mix(seed, bits(*self))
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
        bytes(self.bytes(), seed)
    }
}

// Mixes a number into a hash. Both count, and so does which one is which.
pub const fn mix(seed: u64, n: u64) -> u64 {
    let x = ((seed +% 0x9e3779b97f4a7c15) *% 0xff51afd7ed558ccd ^ n) *% 0xc4ceb9fe1a85ec53;

    x ^ x >> 32
}

// Hashes bytes, sixteen at a time.
pub const fn bytes(data: &[u8], seed: u64) -> u64 {
    let n = data.len();
    let mut h = seed ^ 0xa0761d6478bd642f;
    let mut at = 0usize;

    while n - at > 16 {
        h = fold(word(data, at) ^ 0xe7037ed1a0b428db, word(data, at + 8) ^ h);
        at += 16;
    }

    let mut low = 0u64;
    let mut high = 0u64;

    for i in at..n {
        let x = data[i] as u64;
        let k = (i - at) as u32;

        if k < 8 {
            low = low | x << (k * 8 & 63);
        } else {
            high = high | x << ((k - 8) * 8 & 63);
        }
    }

    fold(
        0xe7037ed1a0b428db ^ n as u64,
        fold(low ^ 0x8ebc6af09c88c6e3, high ^ h),
    )
}

// Eight bytes, the lowest one first.
const fn word(data: &[u8], at: usize) -> u64 {
    let mut x = 0u64;

    for i in 0..8 {
        x = x | (data[at + i] as u64) << (i as u32 * 8 & 63);
    }

    x
}

// Both halves of a product of 128 bits, in one of 64.
const fn fold(a: u64, b: u64) -> u64 {
    let product = (a as u128) *% (b as u128);

    product as u64 ^ (product >> 64) as u64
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
        all = if arms.count() == 0 {
            quote { first }
        } else {
            quote {
                match self {
                    $arms
                    _ => first,
                }
            }
        };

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
