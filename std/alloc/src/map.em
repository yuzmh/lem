// A hash table: open addressing with linear probing in two flat arrays, with a number of slots that
// is a power of two. Removing moves later entries back, so there are no marks of removed ones.

use core::fmt::Write;

pub struct Map<K, V> {
    // One for each slot: 0 if it is empty, or the hash of its key, with the highest bit set.
    hashes: *mut u32,
    pairs: *mut (K, V),
    slots: usize,
    len: usize,
}

// Its memory belongs to nobody else, and changes only through `&mut`.
#[unsafe(mem)]
impl Send for Map<K, V> {}

#[inline]
const fn marked(hash: u64) -> u32 {
    hash as u32 | 0x80000000
}

// The first empty slot from the home of `hash` on. There has to be one.
#[unsafe(mem)]
fn empty(hashes: *mut u32, mask: usize, hash: u32) -> usize {
    let mut i = hash as usize & mask;

    #[unsafe(mem)]
    while *hashes.at(i) != 0 {
        i = i +% 1 & mask;
    }

    i
}

impl Map<K, V> {
    // An empty map, which needs no memory yet.
    pub const fn new() -> Self {
        Self {
            hashes: heap::nowhere::<u32>(),
            pairs: heap::nowhere::<(K, V)>(),
            slots: 0,
            len: 0,
        }
    }

    // An empty map with room for `n` keys.
    pub fn with(n: usize) -> Self {
        let mut map = Self::new();

        map.reserve(n);
        map
    }

    // A map of the pairs that a generator gives, or what else `for` can go through. The last value
    // of a key counts.
    pub fn from<G: Iter<(K, V)>>(all: G) -> Self {
        let mut map = Self::new();

        for (key, value) in all {
            map.put(key, value);
        }

        map
    }

    pub const fn len(&self) -> usize {
        self.len
    }

    pub const fn empty(&self) -> bool {
        self.len == 0
    }

    // Makes room for `more` keys. At most three of four slots are in use.
    pub fn reserve(&mut self, more: usize) {
        let need = self.len + more;

        if need <= self.slots / 4 * 3 {
            return;
        }

        self.rehash((need + need / 3 + 1).max(8).next_pow2());
    }

    // The slot of `key`, whose marked hash is `hash`. `Q` is the key type, or what it stands for.
    #[inline]
    fn slot<Q: Equal>(&self, key: &Q, hash: u32) -> Option<usize> {
        if self.len == 0 {
            return None;
        }

        let mask = self.slots - 1;
        let mut i = hash as usize & mask;

        #[unsafe(mem)]
        loop {
            let found = *self.hashes.at(i);

            if found == 0 {
                return None;
            }

            if found == hash {
                let k: &Q = &(*self.pairs.at(i)).0;

                if *k == *key {
                    return Some(i);
                }
            }

            i = i +% 1 & mask;
        }
    }

    pub fn get<Q: Hash + Equal>(&self, key: &Q) -> Option<&V> {
        let i = self.slot(key, marked(key.hash(0)))?;

        Some(self.peek(i))
    }

    pub fn get_mut<Q: Hash + Equal>(&mut self, key: &Q) -> Option<&mut V> {
        let i = self.slot(key, marked(key.hash(0)))?;

        Some(self.value(i))
    }

    pub fn has<Q: Hash + Equal>(&self, key: &Q) -> bool {
        self.slot(key, marked(key.hash(0))).some()
    }

    // Puts `value` under `key`, and returns what was there.
    pub fn put(&mut self, key: K, value: V) -> Option<V> {
        let hash = marked(key.hash(0));

        match self.slot::<K>(&key, hash) {
            Some(i) => Some(replace(self.value(i), value)),
            None => {
                self.add(hash, key, value);
                None
            },
        }
    }

    // The value under `key`, which is `value` if there was none: `*count.or_put(word, 0) += 1`.
    pub fn or_put(&mut self, key: K, value: V) -> &mut V {
        let hash = marked(key.hash(0));
        let i = match self.slot::<K>(&key, hash) {
            Some(i) => i,
            None => self.add(hash, key, value),
        };

        self.value(i)
    }

    // The same, with a value that `make` only makes if there was none.
    pub fn or_put_with<F: fn() -> V>(&mut self, key: K, make: F) -> &mut V {
        let hash = marked(key.hash(0));
        let i = match self.slot::<K>(&key, hash) {
            Some(i) => i,
            None => self.add(hash, key, make()),
        };

        self.value(i)
    }

    // The value in a slot that is in use. It borrows the map alone, and not the key that led here.
    #[inline]
    fn peek(&self, i: usize) -> &V {
        #[unsafe(mem)]
        {
            &(*self.pairs.at(i)).1
        }
    }

    // The same, to change it.
    #[inline]
    fn value(&mut self, i: usize) -> &mut V {
        #[unsafe(mem)]
        {
            &mut (*self.pairs.at(i)).1
        }
    }

    // Puts a key that is not there into a slot, and returns which one.
    fn add(&mut self, hash: u32, key: K, value: V) -> usize {
        if self.len >= self.slots / 4 * 3 {
            self.reserve(1);
        }

        #[unsafe(mem)]
        {
            let i = empty(self.hashes, self.slots - 1, hash);

            *self.hashes.at(i) = hash;
            self.pairs.at(i).write((key, value));
            self.len += 1;
            i
        }
    }

    // Takes the value under `key` out.
    pub fn remove<Q: Hash + Equal>(&mut self, key: &Q) -> Option<V> {
        let i = self.slot(key, marked(key.hash(0)))?;
        let (_, value) = self.out(i);

        Some(value)
    }

    // Takes the key and the value out of a slot that is in use.
    fn out(&mut self, at: usize) -> (K, V) {
        let mask = self.slots - 1;
        let mut i = at;

        #[unsafe(mem)]
        {
            let pair = self.pairs.at(i).read();
            let mut j = i;

            // Each entry behind the gap that has its home at or before it moves into it.
            loop {
                j = j +% 1 & mask;

                let hash = *self.hashes.at(j);

                if hash == 0 {
                    break;
                }

                if (j -% hash as usize) & mask >= (j -% i) & mask {
                    *self.hashes.at(i) = hash;
                    self.pairs.at(i).write(self.pairs.at(j).read());
                    i = j;
                }
            }

            *self.hashes.at(i) = 0;
            self.len -= 1;
            pair
        }
    }

    // Keeps the entries that `fits` says yes to, which can change their values.
    pub fn keep<F: fn(&K, &mut V) -> bool>(&mut self, fits: F) {
        if self.len == 0 {
            return;
        }

        // It starts behind an empty slot, so that what moves back has not been seen yet.
        let mask = self.slots - 1;
        let mut from = 0usize;

        #[unsafe(mem)]
        while *self.hashes.at(from) != 0 {
            from += 1;
        }

        let mut n = 1usize;

        while n <= mask {
            let i = from + n & mask;

            #[unsafe(mem)]
            if *self.hashes.at(i) != 0 {
                let pair = &mut *self.pairs.at(i);

                if !fits(&pair.0, &mut pair.1) {
                    let _ = self.out(i);

                    continue;
                }
            }

            n += 1;
        }
    }

    // Gives back the slots that the keys do not need.
    pub fn shrink(&mut self) {
        if self.len == 0 {
            *self = Self::new();
            return;
        }

        let slots = (self.len + self.len / 3 + 1).max(8).next_pow2();

        if slots < self.slots {
            self.rehash(slots);
        }
    }

    // Ends all keys and values. The slots stay.
    pub fn clear(&mut self) {
        self.len = 0;

        for i in 0..self.slots {
            #[unsafe(mem)]
            if *self.hashes.at(i) != 0 {
                *self.hashes.at(i) = 0;
                __drop(self.pairs.at(i));
            }
        }
    }

    // Each key with its value, in no order.
    pub fn iter(&self) -> impl Iter<(&K, &V)> {
        for i in 0..self.slots {
            #[unsafe(mem)]
            if *self.hashes.at(i) != 0 {
                let pair = &*self.pairs.at(i);

                yield (&pair.0, &pair.1);
            }
        }
    }

    // The same, to change the values.
    pub fn iter_mut(&mut self) -> impl Iter<(&K, &mut V)> {
        for i in 0..self.slots {
            #[unsafe(mem)]
            if *self.hashes.at(i) != 0 {
                let pair = &mut *self.pairs.at(i);

                yield (&pair.0, &mut pair.1);
            }
        }
    }

    pub fn values_mut(&mut self) -> impl Iter<&mut V> {
        for (_, value) in self.iter_mut() {
            yield value;
        }
    }

    pub fn keys(&self) -> impl Iter<&K> {
        for (key, _) in self.iter() {
            yield key;
        }
    }

    pub fn values(&self) -> impl Iter<&V> {
        for (_, value) in self.iter() {
            yield value;
        }
    }

    // Moves all to `slots` new ones, by the hashes that are stored.
    #[cold]
    #[inline(never)]
    fn rehash(&mut self, slots: usize) {
        let hashes = heap::get::<u32>(slots);
        let pairs = heap::get::<(K, V)>(slots);

        #[unsafe(mem)]
        {
            __fill(hashes as *mut u8, 0, slots * __size::<u32>());

            for i in 0..self.slots {
                let hash = *self.hashes.at(i);

                if hash != 0 {
                    let to = empty(hashes, slots - 1, hash);

                    *hashes.at(to) = hash;
                    pairs.at(to).write(self.pairs.at(i).read());
                }
            }

            heap::give(self.hashes, self.slots);
            heap::give(self.pairs, self.slots);
        }

        self.hashes = hashes;
        self.pairs = pairs;
        self.slots = slots;
    }
}

impl Drop for Map<K, V> {
    fn drop(&mut self) {
        self.clear();

        #[unsafe(mem)]
        {
            heap::give(self.hashes, self.slots);
            heap::give(self.pairs, self.slots);
        }
    }
}

impl Clone for Map<K, V> {
    fn clone(&self) -> Self {
        let mut map = Self::with(self.len);

        for (key, value) in self.iter() {
            map.add(marked(key.hash(0)), K::clone(key), V::clone(value));
        }

        map
    }
}

impl Default for Map<K, V> {
    fn default() -> Self {
        Self::new()
    }
}

impl Equal for Map<K, V> {
    fn equal(&self, other: &Self) -> bool {
        if self.len != other.len {
            return false;
        }

        for (key, value) in self.iter() {
            match other.get::<K>(key) {
                Some(x) if *x == *value => {},
                _ => return false,
            }
        }

        true
    }
}

impl Debug for Map<K, V> {
    fn debug<W: Write>(&self, to: &mut W) {
        let mut before = "{";

        for (key, value) in self.iter() {
            to.write(before);
            key.debug(to);
            to.write(": ");
            value.debug(to);
            before = ", ";
        }

        to.write(if self.len == 0 { "{}" } else { "}" });
    }
}
