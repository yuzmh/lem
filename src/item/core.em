// The module `core`: what each program has without a `use`.
//
// `copy`, `scalar`, `int`, `float` and `list` stand for many types, and only
// have a meaning here: all types that are copied, the native numbers with
// `bool` and pointers, two parts of these, and arrays with slices.

// Values that may be missing, or have failed.

#[try]
#[derive(Copy, Clone, Equal, Order, Hash, Debug)]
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
#[derive(Copy, Clone, Equal, Order, Hash, Debug)]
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

#[derive(Copy, Debug)]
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

impl Default for Option<T> { const fn default() -> Self { None } }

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

// Mixes a number into a hash. Both count, and so does which one is which.
pub const fn mix(seed: u64, n: u64) -> u64 {
    let x = ((seed +% 0x9e3779b97f4a7c15) *% 0xff51afd7ed558ccd ^ n) *% 0xc4ceb9fe1a85ec53;

    x ^ x >> 32
}

// Texts for people.

impl Debug for str {
    fn debug<W: Write>(&self, to: &mut W) { to.write(self.bytes()); }
}

impl Debug for bool {
    fn debug<W: Write>(&self, to: &mut W) {
        to.write(if *self { "true" } else { "false" }.bytes());
    }
}

impl Debug for int {
    fn debug<W: Write>(&self, to: &mut W) {
        let n = bits(*self);

        if *self < 0 {
            to.write("-".bytes());
            digits(to, 0 -% n, 1);
        } else {
            digits(to, n, 1);
        }
    }
}

impl Debug for u128 {
    fn debug<W: Write>(&self, to: &mut W) { wide(to, *self); }
}

impl Debug for i128 {
    fn debug<W: Write>(&self, to: &mut W) {
        let n = bits::<u128>(*self);

        if *self < 0 {
            to.write("-".bytes());
            wide(to, 0 -% n);
        } else {
            wide(to, n);
        }
    }
}

// Writes the shortest text that is this number again.
impl Debug for float {
    fn debug<W: Write>(&self, to: &mut W) {
        let x = *self as f64;
        let mut text = [0u8; 40];
        let at = &mut text as *mut u8;
        let mut n = 0usize;

        for size in 1..18 {
            #[unsafe(mem, ffi)]
            {
                n = snprintf(at, 40, "%.*g\0".bytes() as *const u8, size, x) as usize;

                if strtod(at as *const u8, zero::<*mut *mut u8>()) as Self == *self { break; }
            }
        }

        to.write(&text[0..if n < 40 { n } else { 0 }]);
    }
}

// The address of a pointer.
impl Debug for scalar {
    fn debug<W: Write>(&self, to: &mut W) {
        let mut text = [48u8; 18];
        let mut n = bits(*self);

        text[1] = 'x';

        for i in 0..16 {
            text[17 - i] = "0123456789abcdef".bytes()[(n & 15) as usize];
            n = n >> 4;
        }

        to.write(&text);
    }
}

impl Debug for list {
    fn debug<W: Write>(&self, to: &mut W) {
        let mut isfirst = true;

        to.write("[".bytes());

        for x in self {
            if !isfirst { to.write(", ".bytes()); }

            isfirst = false;
            x.debug(to);
        }

        to.write("]".bytes());
    }
}

extern "C" {
    fn snprintf(to: *mut u8, size: usize, format: *const u8, ...) -> i32;
    fn strtod(from: *const u8, end: *mut *mut u8) -> f64;

    #[name("write")]
    fn output(file: i32, from: *const u8, size: usize) -> isize;
}

// Writes `n` with at least `least` digits.
fn digits<W: Write>(to: &mut W, n: u64, least: usize) {
    let mut text = [48u8; 20];
    let mut at = 20usize;
    let mut left = n;

    while at > 0 && (left > 0 || 20 - at < least) {
        at -= 1;
        text[at] = 48 + (left % 10) as u8;
        left = left / 10;
    }

    to.write(&text[at..20]);
}

// Writes `n` in groups of nine digits, without a division of 128 bits.
fn wide<W: Write>(to: &mut W, n: u128) {
    let mut limbs = [0u64; 4];
    let mut groups = [0u64; 5];
    let mut count = 0usize;

    for i in 0..4 { limbs[i] = (n >> (96 - 32 * i as u32) & 0xffffffff) as u64; }

    while count < 5 {
        let mut rest = 0u64;

        for i in 0..4 {
            let x = rest << 32 | limbs[i];

            limbs[i] = x / 1000000000;
            rest = x % 1000000000;
        }

        groups[count] = rest;
        count += 1;

        if limbs[0] | limbs[1] | limbs[2] | limbs[3] == 0 { break; }
    }

    digits(to, groups[count - 1], 1);

    while count > 1 {
        count -= 1;
        digits(to, groups[count - 1], 9);
    }
}

// A file of the system, which gets texts in larger pieces.
pub struct Output { all: [u8; 256], n: usize, file: i32 }

impl Output {
    pub fn new(file: i32) -> Output { Output { all: [0; 256], n: 0, file } }

    pub fn flush(&mut self) {
        let mut at = 0usize;

        while at < self.n {
            let rest = &self.all[at..self.n];
            let done = #[unsafe(ffi)] output(self.file, rest as *const u8, rest.len());

            if done <= 0 { break; }

            at += done as usize;
        }

        self.n = 0;
    }
}

impl Write for Output {
    fn write(&mut self, text: &[u8]) {
        for x in text {
            if self.n >= 256 { self.flush(); }

            self.all[self.n] = *x;
            self.n += 1;
        }
    }
}

// Returns the code that writes all of `all` and then `end` to `file`.
const fn written(file: Expr, end: Expr, all: &[Expr]) -> Expr {
    let mut body = quote { () };

    for i in 0..all.len() {
        let x = all[i];

        body = quote { { $body; $x.debug(&mut to); } };
    }

    quote {
        {
            let mut to = Output::new($file);

            $body;
            $end.debug(&mut to);
            to.flush();
        }
    }
}

// Write all arguments, one behind the other: to the output, or to that for
// errors, and with an end of the line or without.
pub macro print(all: [Expr]) -> Expr { written(quote { 1 }, quote { "" }, all) }
pub macro println(all: [Expr]) -> Expr { written(quote { 1 }, quote { "\n" }, all) }
pub macro eprint(all: [Expr]) -> Expr { written(quote { 2 }, quote { "" }, all) }
pub macro eprintln(all: [Expr]) -> Expr { written(quote { 2 }, quote { "\n" }, all) }

// Derives. Each makes one expression of the fields of a struct, or of those of
// each variant, for which a pattern gives them the names a0, a1 and so on.

// Returns `field: name0` for all fields of a variant, as a pattern.
const fn names(x: Item, name: &str) -> Items {
    let mut all = quote {};

    for i in 0..x.count() {
        let f = ident(x.field(i).name());

        all = all + quote { $f: ${ident(name, i)} };
    }

    all
}

pub macro Clone(item: Item) -> Items {
    let mut arms = quote {};
    let mut all = quote {};

    for i in 0..item.count() {
        let x = item.field(i);
        let name = ident(x.name());

        if item.isenum() {
            let mut values = quote {};

            for k in 0..x.count() {
                values = values + quote { ${ident(x.field(k).name())}: ${ident("a", k)}.clone() };
            }

            arms = arms + if x.count() == 0 {
                quote { Self::$name => Self::$name }
            } else {
                quote { Self::$name { ${names(x, "a")} } => Self::$name { $values } }
            };
        } else {
            all = all + quote { $name: self.$name.clone() };
        }
    }

    let body = if item.isenum() { quote { match self { $arms } } } else { quote { Self { $all } } };

    quote { impl Clone for ${item.type()} { fn clone(&self) -> Self { $body } } }
}

pub macro Default(item: Item) -> Items {
    let mut all = quote {};
    let mut from = item;
    let mut path = quote { Self };

    if item.isenum() {
        // The first variant is the one to begin with.
        if item.count() == 0 { error("an enum without variants has no value"); }

        from = item.field(0);
        path = quote { Self::${ident(from.name())} };
    }

    for i in 0..from.count() {
        let f = from.field(i);

        all = all + quote { ${ident(f.name())}: ${f.type()}::default() };
    }

    let body = if from.count() == 0 { path } else { quote { $path { $all } } };

    quote { impl Default for ${item.type()} { fn default() -> Self { $body } } }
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

            arms = arms + quote {
                Self::$name { ${names(x, "a")} } => match other {
                    Self::$name { ${names(x, "b")} } => $same,
                    _ => false,
                }
            };
        }
    }

    if item.isenum() {
        all = quote { tag(self) == tag(other) };

        // Without values, the numbers of the variants are all there is.
        if arms.count() > 0 { all = quote { $all && match self { $arms _ => true } }; }
    }

    quote {
        impl Equal for ${item.type()} {
            fn equal(&self, other: &Self) -> bool { $all }
        }
    }
}

pub macro Order(item: Item) -> Items {
    let mut arms = quote {};
    let mut all = quote { Ordering::Same };

    // The last field is the inner one, so that the first one counts most.
    for j in 0..item.count() {
        let i = item.count() - 1 - j;
        let x = item.field(i);
        let name = ident(x.name());

        if !item.isenum() {
            all = quote {
                match self.$name.order(&other.$name) { Ordering::Same => $all, x => x }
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

            arms = arms + quote {
                Self::$name { ${names(x, "a")} } => match other {
                    Self::$name { ${names(x, "b")} } => $inner,
                    _ => tag(self) <=> tag(other),
                }
            };
        }
    }

    if item.isenum() {
        all = quote { tag(self) <=> tag(other) };

        if arms.count() > 0 { all = quote { match self { $arms _ => $all } }; }
    }

    quote {
        impl Order for ${item.type()} {
            fn order(&self, other: &Self) -> Ordering { $all }
        }
    }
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

// Returns the code that writes `name { a: 1, b: 2 }`, `name(1, 2)` or `name`.
const fn shown(x: Item, isself: bool) -> Expr {
    let mut all = quote { to.write(${text(x.name())}.bytes()) };
    let isplain = x.count() > 0 && x.field(0).name() == "0";

    for i in 0..x.count() {
        let f = x.field(i);
        let name = f.name();
        let value = if isself { quote { self.${ident(name)} } } else { ident("a", i) };
        let before = if isplain { if i == 0 { "(" } else { ", " } } else if i == 0 { " { " } else { ", " };

        all = quote { { $all; to.write(${text(before)}.bytes()) } };

        if !isplain {
            all = quote { { $all; to.write(${text(name)}.bytes()); to.write(": ".bytes()) } };
        }

        all = quote { { $all; $value.debug(to) } };
    }

    if x.count() > 0 {
        all = quote { { $all; to.write(${text(if isplain { ")" } else { " }" })}.bytes()) } };
    }

    all
}

pub macro Debug(item: Item) -> Items {
    let mut arms = quote {};

    if item.isenum() {
        for i in 0..item.count() {
            let x = item.field(i);
            let name = ident(x.name());

            arms = arms + if x.count() == 0 {
                quote { Self::$name => ${shown(x, false)} }
            } else {
                quote { Self::$name { ${names(x, "a")} } => ${shown(x, false)} }
            };
        }
    }

    let body = if item.isenum() { quote { match self { $arms } } } else { shown(item, true) };

    quote {
        impl Debug for ${item.type()} {
            fn debug<W: Write>(&self, to: &mut W) { $body; }
        }
    }
}
