// The module `core`: what each program has without a `use`.
//
// `copy`, `scalar` and `list` stand for many types, and only have a meaning
// here: all types that are copied, the native numbers, `bool` and pointers, and
// arrays with slices.

// Values that may be missing, or have failed.

#[try]
#[derive(Copy)]
pub enum Option<T> { Some(T), None }

impl Option<T> {
    pub const fn issome(&self) -> bool {
        match *self { Some(_) => true, None => false }
    }

    pub const fn isnone(&self) -> bool { !self.issome() }

    // Returns the value, or ends the program if there is none.
    pub const fn get(self) -> T {
        match self { Some(x) => x, None => panic!() }
    }

    pub const fn or(self, other: T) -> T {
        match self { Some(x) => x, None => other }
    }

    pub const fn asref(&self) -> Option<&T> {
        match self { Some(x) => Some(x), None => None }
    }

    // Takes the value out, and leaves none behind.
    pub const fn take(&mut self) -> Option<T> { swap(self, None) }

    pub const fn okor<E>(self, wrong: E) -> Result<T, E> {
        match self { Some(x) => Ok(x), None => Err(wrong) }
    }
}

#[try]
#[derive(Copy)]
pub enum Result<T, E> { Ok(T), Err(E) }

impl Result<T, E> {
    pub const fn isok(&self) -> bool {
        match *self { Ok(_) => true, Err(_) => false }
    }

    pub const fn iserr(&self) -> bool { !self.isok() }

    // Returns the value, or ends the program if there is none.
    pub const fn get(self) -> T {
        match self { Ok(x) => x, Err(_) => panic!() }
    }

    pub const fn or(self, other: T) -> T {
        match self { Ok(x) => x, Err(_) => other }
    }

    pub const fn ok(self) -> Option<T> {
        match self { Ok(x) => Some(x), Err(_) => None }
    }

    pub const fn err(self) -> Option<E> {
        match self { Ok(_) => None, Err(x) => Some(x) }
    }
}

// Puts `new` into a place, and returns what was there.
pub const fn swap<T>(at: &mut T, new: T) -> T {
    #[unsafe(mem)]
    {
        let to = at as *mut T;
        let old = to.read();

        to.write(new);
        old
    }
}

// How two values compare: the result of `<=>`.

#[derive(Copy)]
pub enum Ordering { Less, Same, Greater }

impl Ordering {
    pub const fn reverse(self) -> Ordering {
        match self { Less => Greater, Same => Same, Greater => Less }
    }

    // Returns the other one if this is `Same`.
    pub const fn then(self, next: Ordering) -> Ordering {
        if self == Same { next } else { self }
    }
}

// What types can do.

pub trait Clone { fn clone(&self) -> Self; }
pub trait Default { fn default() -> Self; }
pub trait Equal { fn equal(&self, other: &Self) -> bool; }
pub trait Order { fn order(&self, other: &Self) -> Ordering; }
pub trait Hash { fn hash(&self, seed: u64) -> u64; }

// Where texts go.
pub trait Write { fn write(&mut self, text: &[u8]); }
pub trait Debug { fn debug<W: Write>(&self, to: &mut W); }

// What the operators call. With `open`, an impl can have other types than these.

#[open]
pub trait Add { fn add(self, other: Self) -> Self; }
#[open]
pub trait Sub { fn sub(self, other: Self) -> Self; }
#[open]
pub trait Mul { fn mul(self, other: Self) -> Self; }
#[open]
pub trait Div { fn div(self, other: Self) -> Self; }
#[open]
pub trait Rem { fn rem(self, other: Self) -> Self; }
#[open]
pub trait And { fn and(self, other: Self) -> Self; }
#[open]
pub trait Or { fn or(self, other: Self) -> Self; }
#[open]
pub trait Xor { fn xor(self, other: Self) -> Self; }
#[open]
pub trait Shl { fn shl(self, other: Self) -> Self; }
#[open]
pub trait Shr { fn shr(self, other: Self) -> Self; }
#[open]
pub trait Neg { fn neg(self) -> Self; }
#[open]
pub trait Not { fn not(self) -> Self; }

// What `a[i]` calls. With `indexmut`, `a[i]` can change.
#[open]
pub trait Index { fn index(&self, at: usize) -> &Self; }
#[open]
pub trait IndexMut { fn indexmut(&mut self, at: usize) -> &mut Self; }

impl Clone for copy { const fn clone(&self) -> Self { *self } }

impl Default for scalar { const fn default() -> Self { #[unsafe(mem)] zero::<Self>() } }

impl Equal for scalar { const fn equal(&self, other: &Self) -> bool { *self == *other } }

impl Order for scalar {
    const fn order(&self, other: &Self) -> Ordering { *self <=> *other }
}

impl Hash for scalar {
    const fn hash(&self, seed: u64) -> u64 { mix(seed, bits(*self)) }
}

impl Equal for list {
    const fn equal(&self, other: &Self) -> bool {
        if self.len() != other.len() { return false; }

        for i in 0..self.len() {
            if !self[i].equal(&other[i]) { return false; }
        }

        true
    }
}

impl Order for list {
    const fn order(&self, other: &Self) -> Ordering {
        let n = if self.len() < other.len() { self.len() } else { other.len() };

        for i in 0..n {
            let one = self[i].order(&other[i]);

            if one != Same { return one; }
        }

        self.len() <=> other.len()
    }
}

impl Hash for list {
    const fn hash(&self, seed: u64) -> u64 {
        let mut all = mix(seed, self.len() as u64);

        for x in self { all = x.hash(all); }

        all
    }
}

impl Equal for str {
    const fn equal(&self, other: &str) -> bool { self.bytes().equal(other.bytes()) }
}

impl Order for str {
    const fn order(&self, other: &str) -> Ordering { self.bytes().order(other.bytes()) }
}

impl Hash for str {
    const fn hash(&self, seed: u64) -> u64 { self.bytes().hash(seed) }
}

// Mixes a number into a hash.
pub const fn mix(seed: u64, n: u64) -> u64 {
    let x = (seed ^ n) *% 0x9e3779b97f4a7c15;

    x ^ x >> 32
}
