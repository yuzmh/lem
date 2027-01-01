mod inner {
    pub static LIMIT: Atomic<u32> = Atomic::new(3);

    pub struct Pair<T, N: usize> {
        pub all: [T; N],
    }

    impl Pair<T, N> {
        #[inline(never)]
        pub fn first<F: fn(&T) -> u32>(&self, f: F) -> u32 {
            f(&self.all[N - 1])
        }
    }
}

use inner::Pair;

#[inline(never)]
fn twice(x: u32) -> u32 {
    x * 2
}

fn main() {
    let p = Pair::<Option<u32>, 2> { all: [None, Some(4)] };
    let n = p.first(|x| if let Some(n) = x { *n } else { 1 });

    assert!(twice(n) == 8 && inner::LIMIT.load(SeqCst) == 3);
}
