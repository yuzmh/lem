// References that are stored behind others.

extern "C" {
    fn malloc(size: usize) -> *mut u8;
    fn free(at: *mut u8);
}

struct Vec<T> { at: *mut T, n: usize, cap: usize }

impl Vec<T> {
    fn new() -> Vec<T> { Vec { at: 0usize as *mut T, n: 0, cap: 0 } }

    fn push(&mut self, x: T) {
        #[unsafe(mem, ffi)]
        {
            if self.n == self.cap {
                let cap = if self.cap == 0 { 4 } else { self.cap * 2 };
                let new = malloc(cap * size_of::<T>()) as *mut T;

                for i in 0..self.n { new.at(i).write(self.at.at(i).read()); }

                free(self.at as *mut u8);
                self.at = new;
                self.cap = cap;
            }

            self.at.at(self.n).write(x);
            self.n += 1;
        }
    }

    fn get(&self, i: usize) -> &T {
        assert!(i < self.n);
        #[unsafe(mem)] &*self.at.at(i)
    }
}

impl Drop for Vec<T> {
    fn drop(&mut self) { #[unsafe(mem, ffi)] free(self.at as *mut u8); }
}

#[test]
fn list() {
    let a = 1u32;
    let b = 2u32;
    let mut all = Vec::<&u32>::new();

    for i in 0..10 { all.push(if i % 2 == 0 { &a } else { &b }); }

    let first = *all.get(0);

    // This only borrows from `a` and `b`, and not from `all`.
    all.push(first);
    assert!(**all.get(1) + *first == 3);
}

fn set(to: &mut &u32, r: &u32) { *to = r; }

#[test]
fn stored() {
    let x = 5u32;
    let y = 6u32;
    let mut r = &x;

    set(&mut r, &y);
    assert!(*r == 6);
}

struct Tree { value: u32, up: Option<&Tree> }

#[test]
fn trees() {
    let root = Tree { value: 1, up: None };
    let leaf = Tree { value: 2, up: Some(&root) };

    assert!(leaf.up.get().value + leaf.value == 3);
}
