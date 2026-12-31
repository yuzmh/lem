use core::iter;

#[test]
fn chains_compute_when_asked() {
    let a = [1u32, 2, 3, 4, 5];
    let odd = iter::filter(&a, |x| **x % 2 == 1);

    same!(iter::sum(iter::map(odd, |x| *x * 10)), 90);
    same!(iter::fold(0u32..5, 1u32, |so, x| so * (x + 1)), 120);
    same!(iter::count(0..7), 7);
}

#[test]
fn questions_stop_early() {
    assert!(iter::any(0..10, |x| x == 3) && !iter::any(0..10, |x| x > 9));
    assert!(iter::all(0..10, |x| x < 10) && !iter::all(0..10, |x| x < 5));
    assert!(iter::all(0..0, |x| false));
}

fn below(n: u32) -> impl Iter<u32> {
    for i in 0..n {
        yield i;
    }
}

struct Down {
    n: u32,
}

impl Iter<u32> for Down {
    fn next(&mut self) -> Option<u32> {
        if self.n == 0 {
            return None;
        }

        self.n -= 1;
        Some(self.n)
    }
}

fn total<G: Iter<u32>>(all: G) -> u32 {
    let mut sum = 0;

    for x in all {
        sum += x;
    }

    sum
}

#[test]
fn values_have_functions() {
    let k = 3;

    same!(below(9).filter(|x| *x % 2 == 0).map(|x| x * k).sum(), 60);
    same!(Down { n: 4 }.map(|x| x + 1).sum(), 10);
    same!(below(10).skip(2).take(3).fold(0u32, |so, x| so * 10 + x), 234);
    same!(below(3).chain(Down { n: 3 }).fold(0u32, |so, x| so * 10 + x), 12210);
    same!(below(9).until(|x| *x == 4).count(), 4);
    assert!(below(5).any(|x| x == 4) && !below(5).all(|x| x == 4));
    same!(total(below(5).map(|x| x * 2)), 20);
}

#[test]
fn pairs() {
    let mut sum = 0;

    for (i, x) in below(5).zip(Down { n: 3 }).map(|p| p).index() {
        let (a, b) = x;

        sum += i as u32 * 100 + a * 10 + b;
    }

    same!(sum, 333);
    same!(below(5).zip(&[true, false]).count(), 2);
}

#[test]
fn borrowed() {
    let mut all = below(6);

    for x in &mut all {
        if x == 2 {
            break;
        }
    }

    same!(total(&mut all), 12);
    assert!(all.next().none());

    let mut some = below(3);
    let object: &mut dyn Iter<u32> = &mut some;

    assert!(object.next().some());
}
