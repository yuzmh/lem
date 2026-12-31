// Objects that a call can change: `dyn mut fn`.

use alloc::Box;
use alloc::Vec;

fn counter(step: u32) -> Box<dyn mut fn() -> u32> {
    let mut n = 0u32;

    Box::new(|| {
        n += step;
        n
    })
}

fn thrice(f: &mut dyn mut fn(u32)) {
    for i in 0..3 {
        f(i);
    }
}

struct Button {
    pressed: Box<dyn mut fn(u32) -> bool>,
}

impl Button {
    fn press(&mut self, by: u32) -> bool {
        (self.pressed)(by)
    }
}

fn plus(x: u32) -> u32 {
    x + 1
}

#[test]
fn owned() {
    let mut a = counter(2);
    let mut b = counter(5);

    assert!(a() == 2 && a() == 4 && b() == 5 && a() == 6);
}

#[test]
fn borrowed() {
    let mut sum = 0;
    let mut add = |x: u32| sum += x + 1;

    thrice(&mut add);
    thrice(&mut |x: u32| sum += x);
    assert!(sum == 9);
}

#[test]
fn stored() {
    let mut last = Vec::<u32>::new();
    let mut b = Button {
        pressed: Box::new(|by: u32| {
            last.push(by);
            last.len() > 1
        }),
    };

    assert!(!b.press(1) && b.press(2) && b.press(3));

    let mut n = 10;
    let mut all = Vec::<Box<dyn mut fn(u32) -> u32>>::new();
    let k = 3;

    all.push(Box::new(plus));
    all.push(Box::new(|x| x * k));
    all.push(Box::new(|x| {
        n += x;
        n
    }));
    assert!((all[0])(1) == 2 && (all[1])(2) == 6 && (all[2])(1) == 11 && (all[2])(1) == 12);
}
