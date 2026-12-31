// Memory that several threads change at once.

/// Which other changes of memory a thread sees together with an atomic one.
#[bare]
#[derive(Copy, Equal)]
pub enum Sync {
    /// Only this value matters.
    Relaxed,
    /// What comes later stays behind it.
    Acquire,
    /// What comes before stays before it.
    Release,
    /// Both.
    AcqRel,
    /// All threads also see all of these in one order.
    SeqCst,
}

/// An integer, a `bool` or a pointer that changes behind a `&`.
#[atomic]
pub struct Atomic<T> {
    value: T,
}

// Each is one function of the compiler, and returns the value from before.
macro changes(all: [Expr]) -> Items {
    let mut out: Items = quote {};

    for i in 0..all.len() / 2 {
        let name = all[2 * i];
        let does = all[2 * i + 1];

        out = out
            + quote {
                impl Atomic<T> {
                    #[inline]
                    pub const fn $name(&self, x: T, how: Sync) -> T {
                        #[unsafe(mem)]
                        $does(&self.value, x, how as u32)
                    }
                }
            };
    }

    out
}

changes!(
    swap, __swap,
    add, __add_at,
    sub, __sub_at,
    and, __and_at,
    or, __or_at,
    xor, __xor_at,
    min, __min_at,
    max, __max_at
);

impl Atomic<T> {
    pub const fn new(value: T) -> Atomic<T> {
        Atomic { value }
    }

    #[inline]
    #[pre(how as u32 != 2 && how as u32 != 3)]
    pub const fn load(&self, how: Sync) -> T {
        #[unsafe(mem)]
        __load(&self.value, how as u32)
    }

    #[inline]
    #[pre(how as u32 != 1 && how as u32 != 3)]
    pub const fn store(&self, x: T, how: Sync) {
        #[unsafe(mem)]
        __store(&self.value, x, how as u32);
    }

    /// Set it to `new`, but only if it is `old`. Return what it was.
    #[inline]
    pub const fn cas(&self, old: T, new: T, how: Sync) -> T {
        #[unsafe(mem)]
        __cas(&self.value, old, new, how as u32)
    }
}

/// Order all memory around this.
#[inline]
pub fn fence(how: Sync) {
    __fence(how as u32);
}
