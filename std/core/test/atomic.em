static COUNT: Atomic<u32> = Atomic::new(0);

fn change(how: Sync) -> u32 {
    COUNT.store(5, SeqCst);
    COUNT.add(3, how);
    COUNT.xor(1, how);
    COUNT.cas(9, 40, how);
    COUNT.load(Relaxed)
}

#[test]
fn orders() {
    // An order that is only known now does the same.
    for how in &[Relaxed, Acquire, Release, AcqRel, SeqCst] {
        assert!(change(*how) == 40);
    }
}
