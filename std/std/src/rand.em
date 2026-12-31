// Random numbers.

use sys::{host::rand as host, Error};

// Fills `to` with bytes that nobody can guess, such as for a key.
pub fn secret(to: &mut [u8]) -> Result<(), Error> {
    host::random(to)
}

// Numbers for games, tests and simulations (xoshiro256++). They are fast, and can be guessed.
#[derive(Clone)]
pub struct Rand {
    state: [u64; 4],
}

impl Rand {
    // Begins somewhere else each time.
    pub fn new() -> Self {
        let mut bytes = [0u8; 8];

        // Without random bytes, the time has to do.
        if secret(&mut bytes).err() {
            return Self::from(time::unix());
        }

        let mut seed = 0u64;

        for x in &bytes {
            seed = seed << 8 | *x as u64;
        }

        Self::from(seed)
    }

    // Gives the same numbers for the same `seed`.
    pub fn from(seed: u64) -> Self {
        let mut state = [0u64; 4];
        let mut n = seed;

        for x in &mut state {
            n +%= 0x9e3779b97f4a7c15;

            let mut y = (n ^ n >> 30) *% 0xbf58476d1ce4e5b9;

            y = (y ^ y >> 27) *% 0x94d049bb133111eb;
            *x = y ^ y >> 31;
        }

        Self { state }
    }

    // Any number.
    pub fn next(&mut self) -> u64 {
        let [a, b, c, d] = self.state;
        let all = __rotl(a +% d, 23) +% a;
        let (c, d) = (c ^ a, d ^ b);

        self.state = [a ^ d, b ^ c, c ^ b << 17, __rotl(d, 45)];
        all
    }

    // A number below `n`, all with the same chance.
    #[pre(n > 0)]
    #[post(result < n)]
    pub fn below(&mut self, n: u64) -> u64 {
        // The first numbers are left out, so that the rest can be divided into equal parts.
        let first = (0 -% n) % n;

        loop {
            let x = self.next();

            if x >= first {
                return x % n;
            }
        }
    }

    // A number from `a` to below `b`, all with the same chance. They can be any integers.
    #[pre(a < b)]
    pub fn range<T>(&mut self, a: T, b: T) -> T {
        // The difference of two numbers of 64 bits fits into one without a sign.
        a +% self.below((b as u64) -% (a as u64)) as T
    }

    // One of the values, all with the same chance, or `None` if there is none.
    pub fn pick<T>(&mut self, all: &[T]) -> Option<&T> {
        if all.len() == 0 {
            return None;
        }

        Some(&all[self.below(all.len() as u64) as usize])
    }

    // A number from 0 to below 1.
    pub fn float(&mut self) -> f64 {
        (self.next() >> 11) as f64 / 9007199254740992.0
    }

    // Puts the values into any order.
    pub fn shuffle<T>(&mut self, all: &mut [T]) {
        for i in 1..all.len() {
            all.swap(i, self.below(i as u64 + 1) as usize);
        }
    }
}
