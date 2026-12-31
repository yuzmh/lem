// Generators that take others drop what they hold, once.

struct Noisy {
    n: u32,
}

static ENDS: Atomic<u32> = Atomic::new(0);

impl Drop for Noisy {
    fn drop(&mut self) {
        ENDS.add(1, SeqCst);
    }
}

fn some() -> impl Iter<Noisy> {
    for i in 0..5 {
        yield Noisy { n: i };
    }
}

#[test]
fn chains_drop() {
    let n = some().map(|d| d).filter(|d| d.n > 1).take(2).map(|d| d.n).sum();

    assert!(n == 5 && ENDS.load(SeqCst) == 4);

    {
        let mut two = some().zip(some());

        assert!(two.next().some());
    }

    assert!(ENDS.load(SeqCst) == 6);
}
