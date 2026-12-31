// Values that borrow, stored behind references for longer than they live.

struct List {
    r: &u32,
    n: u32,
}

impl List {
    fn put(&mut self, r: &u32) {
        self.r = r;
    }

    fn first(&self) -> &u32 {
        self.r
    }

    fn number(&self) -> &u32 {
        &self.n
    }
}

fn short() {
    let y = 1u32;
    let mut l = List { r: &y, n: 0 };

    {
        let x = 2u32;

        l.put(&x);
    } //! `x` cannot end here
    assert!(*l.r == 2);
}

fn changed() {
    let mut x = 1u32;
    let y = 1u32;
    let mut l = List { r: &y, n: 0 };

    l.put(&x);
    x = 2; //! `x` cannot change
    assert!(*l.first() == 1);
}

// What `first` returns borrows from `y`, and not from the list.
fn fine() {
    let y = 1u32;
    let mut l = List { r: &y, n: 0 };
    let f = l.first();

    l.n = 5;
    assert!(*f == 1);
}

fn itself() {
    let y = 1u32;
    let mut l = List { r: &y, n: 0 };
    let f = l.number();

    l.n = 5; //! `l.n` cannot change
    assert!(*f == 0);
}

fn local(l: &mut List) {
    let x = 1u32;

    l.r = &x;
} //! `x` cannot end here

fn through(l: &mut List, r: &u32) {
    twice(l, r);
}

fn twice(l: &mut List, r: &u32) {
    l.put(r);
}

fn far() {
    let y = 1u32;
    let mut l = List { r: &y, n: 0 };

    {
        let x = 2u32;

        through(&mut l, &x);
    } //! `x` cannot end here
    assert!(*l.r == 2);
}

struct Holder {
    l: &mut List,
}

fn inside() {
    let y = 1u32;
    let mut l = List { r: &y, n: 0 };

    {
        let x = 2u32;
        let h = Holder { l: &mut l };

        h.l.r = &x;
    } //! `x` cannot end here
    assert!(*l.r == 2);
}

// A function that calls itself may do all that its types allow.
fn again(l: &mut List, r: &u32, n: u32) {
    if n > 0 {
        again(l, r, n - 1);
    } else {
        l.r = r;
    }
}

fn recursive() {
    let y = 1u32;
    let mut l = List { r: &y, n: 0 };

    {
        let x = 2u32;

        again(&mut l, &x, 3);
    } //! `x` cannot end here
    assert!(*l.r == 2);
}

fn pointer(at: *mut &u32, l: &mut List) {
    let x = 2u32;

    #[unsafe(mem)]
    {
        *at = &x;
    }
} //! `x` cannot end here

fn swapped(a: &mut &u32, b: &mut &u32) {
    let t = *a;

    *a = *b;
    *b = t;
}

fn swaps() {
    let x = 1u32;
    let mut r = &x;

    {
        let y = 2u32;
        let mut s = &y;

        swapped(&mut r, &mut s);
    } //! `y` cannot end here
    assert!(*r == 2);
}
