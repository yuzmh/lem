// Atomics and assembly.

static COUNT: atomic<u32> = atomic::new(0);
static OTHER: atomic<u32> = atomic::new(0);

fn next() -> u32 { COUNT.add(1) }

#[test]
fn counting() {
    let first = next();

    next();

    assert!(next() == first + 2 && COUNT.load() == first + 3);
    assert!(OTHER.load() == 0);
}

struct Lock { taken: atomic<bool> }

impl Lock {
    fn enter(&self) { while self.taken.swap(true, acquire) {} }
    fn leave(&self) { self.taken.store(false, release); }
}

static LOCK: Lock = Lock { taken: atomic::new(false) };

#[test]
fn locks() {
    LOCK.enter();
    assert!(LOCK.taken.load());
    LOCK.leave();
    assert!(!LOCK.taken.load());
}

fn all() -> i32 {
    let a = atomic::new(-5i32);

    a.sub(1, relaxed);
    a.max(3, acqrel);
    a.min(7);
    a.or(8);
    a.xor(1);
    a.and(14);

    let was = a.cas(10, 20);

    a.cas(11, 30, relaxed);
    atomic::fence(seqcst);
    was + a.load(acquire)
}

const ALL: i32 = all();

#[test]
fn every() {
    assert!(all() == 30 && ALL == 30);

    let mut n = 1u8;
    let p = atomic::new(&mut n as *mut u8);

    assert!(p.load() == &mut n as *mut u8);
}

#[when(arch == "x86_64")]
fn ticks() -> u64 {
    let low: u32;
    let high: u32;

    #[unsafe(asm)]
    asm!("rdtsc", out("eax") low, out("edx") high);

    (high as u64) << 32 | low as u64
}

#[when(arch == "x86_64")]
fn sum(a: u64, b: u64) -> u64 {
    let mut c = a;

    #[unsafe(asm)]
    asm!("add rax, rbx", inout("rax") c, in("rbx") b);

    c
}

#[when(arch == "x86_64")]
#[test]
fn instructions() {
    let first = ticks();

    assert!(ticks() >= first && sum(3, 4) == 7);
}
