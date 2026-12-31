// When values end that a statement makes on its way.

use alloc::Vec;

struct Mark(*mut Vec<u32>, u32);

impl Mark {
    fn get(&self) -> &u32 {
        &self.1
    }

    fn both(&self) -> (u32, u32) {
        (self.1, self.1 + 1)
    }

    fn maybe(&self) -> Option<u32> {
        if self.1 > 0 { Some(self.1) } else { None }
    }
}

impl Drop for Mark {
    fn drop(&mut self) {
        #[unsafe(mem)]
        (*self.0).push(self.1);
    }
}

#[test]
fn a_copy_lets_it_end() {
    let mut ended = Vec::<u32>::new();
    let to = &mut ended as *mut Vec<u32>;
    let seen = || #[unsafe(mem)] (*to).len();

    let a = *Mark(to, 1).get();
    assert!(a == 1 && seen() == 1);

    let (b, c) = Mark(to, 2).both();
    assert!(b == 2 && c == 3 && seen() == 2);

    let Some(d) = Mark(to, 4).maybe() else { panic!("none") };
    assert!(d == 4 && seen() == 3);

    let e = Mark(to, 5).1 + 1;
    assert!(e == 6 && seen() == 4);

    let f: u32 = if a == 1 { *Mark(to, 6).get() } else { 0 };
    assert!(f == 6 && seen() == 5);
}

#[test]
fn a_reference_keeps_it() {
    let mut ended = Vec::<u32>::new();
    let to = &mut ended as *mut Vec<u32>;
    let seen = || #[unsafe(mem)] (*to).len();

    {
        let a = Mark(to, 1).get();
        let b = &Mark(to, 2);
        let c = Some(Mark(to, 3).get());

        assert!(*a == 1 && b.1 == 2 && c == Some(&3) && seen() == 0);
    }

    // The last one first.
    #[unsafe(mem)]
    assert!((*to)[..] == [3u32, 2, 1][..]);
}

#[test]
fn the_value_itself_stays() {
    let mut ended = Vec::<u32>::new();
    let to = &mut ended as *mut Vec<u32>;
    let seen = || #[unsafe(mem)] (*to).len();

    for i in 0..3 {
        let a = Mark(to, i);

        assert!(a.1 == i && seen() == i as usize);
    }

    same!(seen(), 3);
}
