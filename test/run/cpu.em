// Atomics and assembly.

static COUNT: Atomic<u32> = Atomic::new(0);
static OTHER: Atomic<u32> = Atomic::new(0);

fn next() -> u32 {
    COUNT.add(1, SeqCst)
}

#[test]
fn counting() {
    let first = next();

    next();

    assert!(next() == first + 2 && COUNT.load(SeqCst) == first + 3);
    assert!(OTHER.load(SeqCst) == 0);
}

struct Lock {
    taken: Atomic<bool>,
}

impl Lock {
    fn enter(&self) {
        while self.taken.swap(true, Acquire) {}
    }

    fn leave(&self) {
        self.taken.store(false, Release);
    }
}

static LOCK: Lock = Lock {
    taken: Atomic::new(false),
};

#[test]
fn locks() {
    LOCK.enter();
    assert!(LOCK.taken.load(SeqCst));
    LOCK.leave();
    assert!(!LOCK.taken.load(SeqCst));
}

fn all() -> i32 {
    let a = Atomic::new(-5i32);

    a.sub(1, Relaxed);
    a.max(3, AcqRel);
    a.min(7, SeqCst);
    a.or(8, SeqCst);
    a.xor(1, SeqCst);
    a.and(14, SeqCst);

    let was = a.cas(10, 20, SeqCst);

    a.cas(11, 30, Relaxed);
    core::atomic::fence(SeqCst);
    was + a.load(Acquire)
}

const ALL: i32 = all();

#[test]
fn every() {
    assert!(all() == 30 && ALL == 30);

    let mut n = 1u8;
    let p = Atomic::new(&mut n as *mut u8);

    assert!(p.load(SeqCst) == &mut n as *mut u8);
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

#[when(arch == "x86_64")]
#[test]
fn chosen() {
    let mut sum = 5u64;
    let twice: u64;
    let half: f64;

    #[unsafe(asm)]
    {
        asm!("lea {1}, [{0} + {2}]\n add {0}, 1", inout("any") sum, out("any") twice, in("any") 7u64);
        asm!("movaps {0}, {1}\n mulsd {0}, {2}", out("any") half, in("any") 3.0, in("any") 0.5);
    }

    assert!(sum == 6 && twice == 12 && half == 1.5);
}

#[when(arch == "aarch64")]
#[test]
fn chosen() {
    let mut sum = 5u32;

    #[unsafe(asm)]
    asm!("add {0:w}, {0:w}, {1:w}", inout("any") sum, in("any") 7u32);
    assert!(sum == 12);
}

// Memory of a device, which no access is left out of.
#[unsafe(mem)]
fn device(p: *mut u32) -> u32 {
    #[unsafe(mem)]
    {
        __poke(p, 7);

        let x = __peek(p);

        __poke(p, x + 1);
        __peek(p)
    }
}

#[test]
fn devices() {
    let mut x = 1u32;

    assert!(
        #[unsafe(mem)]
        device(&mut x as *mut u32)
            == 8
            && x == 8
    );
}
