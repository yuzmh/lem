// Atomics and assembly that make no sense.

static COUNT: Atomic<u32> = Atomic::new(0);
static PLAIN: u32 = 0;

const FIRST: u32 = {
    #[unsafe(mem)]
    __add_at(&PLAIN, 1, 0) //! a static cannot be used while
};

fn order(a: &Atomic<u32>) {
    a.load(Release); //! this call breaks a condition
}

fn large(a: &Atomic<u128>) {} //! an atomic is an integer of up to 64 bits

fn flag(a: &Atomic<bool>) {
    a.add(true, SeqCst); //! `bool` has no `__add_at`
}

#[pure] //! may change memory of others
fn quiet(a: &Atomic<u32>) -> u32 {
    a.load(SeqCst)
}

fn nop() {
    asm!("nop"); //! assembly needs `#[unsafe(asm)]`
}

fn copied(a: &Atomic<u32>) {
    let b = *a; //! cannot be moved out
}

fn chosen(x: u32) {
    #[unsafe(asm)]
    asm!("inc {1}", in("any") x); //! `{1}` is no argument
}
