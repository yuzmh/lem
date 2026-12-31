use alloc::{vec, Vec};
use drop::{counted, Counted};

#[test]
fn grows_and_shrinks() {
    let mut v = Vec::<u32>::new();

    assert!(v.empty() && v.cap() == 0);

    for i in 0..1000 {
        v.push(i);
    }

    same!(v.len(), 1000);
    assert!(v.cap() >= 1000 && v[999] == 999);

    for i in 0..995 {
        v.pop();
    }

    v.shrink();
    same!(v.cap(), 5);
    assert!(*v == [0, 1, 2, 3, 4]);
    v.clear();
    v.shrink();
    assert!(v.pop() == None && v.cap() == 0);
}

#[test]
fn made_from_values() {
    let squares = Vec::from((0..4).map(|x| x * x));
    let mut room = Vec::<u8>::with(100);

    assert!(*squares == [0, 1, 4, 9] && room.cap() == 100 && room.empty());
    room.reserve(200);
    assert!(room.cap() >= 200);
    assert!(*vec!(7) == [7]);
}

#[test]
fn inside() {
    let mut v = vec!(1, 3, 4);

    v.insert(1, 2);
    v.insert(4, 5);
    v.insert(0, 0);
    assert!(*v == [0, 1, 2, 3, 4, 5]);
    same!(v.remove(0), 0);
    same!(v.remove(4), 5);
    same!(v.take(0), 1);
    assert!(*v == [4, 2, 3]);
    same!(v.take(2), 3);
    v.keep(|x| *x % 2 == 0);
    assert!(*v == [4, 2]);
    v.extend(&[8, 6]);
    assert!(*v == [4, 2, 8, 6]);
}

#[test]
fn all_that_slices_can_do() {
    let mut v = vec!(3, 1, 2);
    let mut sum = 0;

    v.sort();

    for x in &v {
        sum += *x;
    }

    for x in &mut v {
        *x *= 10;
    }

    v[0] = 11;
    assert!(sum == 6 && *v == [11, 20, 30] && v.has(&20) && v.search(&30) == Ok(2));
    same!(v.first(), Some(&11));
    assert!(v[1..] == [20, 30]);
}

#[test]
fn compared_and_copied() {
    let a = vec!(1, 2);
    let b = a.clone();

    assert!(a == b && a < vec!(2) && a > vec!(1));
    same!(a.hash(0), b.hash(0));
    same!(Vec::<u8>::default().len(), 0);
}

#[test]
fn repeated_truncated_and_without_neighbors() {
    let mut v = Vec::repeat(7u8, 3);

    assert!(*v == [7, 7, 7] && Vec::repeat(1, 0).empty());
    v.trunc(5);
    same!(v.len(), 3);
    v = vec!(1, 1, 2, 2, 2, 3, 1, 1);
    v.dedup();
    assert!(*v == [1, 2, 3, 1]);
    v.trunc(1);
    v.dedup();
    let none: alloc::Vec<u8> = vec!();

    assert!(*v == [1] && none.empty());

    let mut n = 0u32;
    let count = &mut n as *mut u32;

    {
        let mut all = Vec::<Counted>::new();

        all.push(counted(count, 1));
        all.push(counted(count, 1));
        all.push(counted(count, 2));
        all.dedup();
        same!(n, 1);
    }

    same!(n, 3);
}

#[test]
fn values_end_once() {
    let mut n = 0u32;
    let count = &mut n as *mut u32;

    {
        let mut v = Vec::<Counted>::new();

        for i in 0..10 {
            v.push(counted(count, i));
        }

        v.trunc(8);
        same!(n, 2);
        let gone = v.remove(0);
        v.keep(|x| x.id < 5);
        same!(n, 5);
        same!(v.len(), 4);
    }

    same!(n, 10);
}

#[test]
fn values_move_out() {
    let mut n = 0u32;
    let count = &mut n as *mut u32;

    {
        let v = vec!(counted(count, 1), counted(count, 2), counted(count, 3));
        let mut all = v.each();
        let first = all.next().get();

        same!(first.id, 1);
    }

    same!(n, 3);
}

#[test]
fn values_without_size() {
    let mut v = Vec::<()>::new();

    for i in 0..100 {
        v.push(());
    }

    same!(v.len(), 100);
    assert!(v.pop().some());
    v.clear();
    assert!(v.empty());
}

#[align(64)]
struct Line {
    x: u8,
}

#[test]
fn large_alignments() {
    let mut v = vec!(Line { x: 0 });

    for i in 1..50 {
        v.push(Line { x: i });
        same!(&v[0] as *const Line as usize % 64, 0);
    }

    for i in 0..50 {
        same!(v[i].x, i as u8);
    }
}

#[test(panic)]
fn past_the_end() {
    let v = vec!(1);

    v[core::mem::keep(1)];
}

#[test(panic)]
fn too_large() {
    Vec::<u64>::with(!0usize / 2);
}

#[test]
fn a_list_tells_no_type_before_the_end() {
    let mut a = Vec::new();

    a.push(1);
    assert!(*a == [1]);
}

#[test]
fn what_comes_out_does_not_borrow_the_list() {
    let (a, b) = (1, 2);
    let mut all = Vec::new();

    all.push(&a);
    all.push(&b);

    let last = all.pop().get();
    let first = all.pop().get();

    all.push(last);
    same!(*first + *last, 3);
    same!(all.each().map(|x| *x).sum(), 2);
}
