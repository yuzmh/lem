// Atomics and assembly that make no sense.

static COUNT: atomic<u32> = atomic::new(0);
const FIRST: u32 = COUNT.add(1); //! a static cannot be used while

fn order(a: &atomic<u32>) {
    a.load(release); //! cannot have this order
}

fn large(a: &atomic<u128>) {} //! an atomic is an integer of up to 64 bits

fn flag(a: &atomic<bool>) {
    a.add(true); //! has no function `add`
}

#[pure] //! may change memory of others
fn quiet(a: &atomic<u32>) -> u32 {
    a.load()
}

fn nop() {
    asm!("nop"); //! assembly needs `#[unsafe(asm)]`
}

fn copied(a: &atomic<u32>) {
    let b = *a; //! cannot be moved out
}

fn chosen(x: u32) {
    #[unsafe(asm)]
    asm!("inc {1}", in("any") x); //! `{1}` is no argument
}
