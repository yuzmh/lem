use alloc::{list, vec, Vec};
use counted::Counted;

#[test]
fn a_new_one_has_no_memory() {
    let v = Vec::<u32>::new();

    assert!(v.isempty() && v.capacity() == 0);
}

#[test]
fn grows_and_keeps_all() {
    let mut v = Vec::<u64>::new();

    for i in 0u64..1000 {
        v.push(i * i);
    }

    same!(v.len(), 1000);
    same!(v[999], 998001);
    same!(v.pop(), Some(998001));
    v.shrink();
    same!(v.capacity(), 999);
}

#[test]
fn puts_and_takes_in_the_middle() {
    let mut v = list!(1, 2, 4);

    v.insert(2, 3);
    v.insert(0, 0);
    same!(v, list!(0, 1, 2, 3, 4));
    same!(v.remove(1), 1);
    same!(v.swapremove(0), 0);
    same!(v, list!(4, 2, 3));
}

#[test]
fn keeps_what_fits() {
    let mut v = Vec::<i32>::from(0..10);

    v.retain(|x| *x % 3 == 0);
    same!(v, list!(0, 3, 6, 9));
}

#[test]
fn changes_in_place() {
    let mut v = list!(3, 1, 2);

    v[0] += 4;
    core::sort::sort(v.allmut());
    same!(v, list!(1, 2, 7));
    v.extend(&[8, 9]);
    same!(v.len(), 5);
}

#[test]
fn every_value_ends_once() {
    let mut n = 0;

    {
        let mut v = Vec::<Counted>::new();

        for _ in 0..10 {
            v.push(Counted::new(&mut n));
        }

        v.remove(3);
        same!(n, 1);
        v.truncate(7);
        same!(n, 3);
    }

    same!(n, 10);
}

#[test]
fn moves_values_out() {
    let mut n = 0;

    {
        let mut v = Vec::<Counted>::new();

        for _ in 0..5 {
            v.push(Counted::new(&mut n));
        }

        for _ in v.each() {
            break;
        }
    }

    same!(n, 5);
    same!(core::iter::sum::<vec::Each<i32>, i32>(list!(1, 2, 3).each()), 6);
}

#[test]
fn values_without_a_size() {
    let mut v = Vec::<()>::new();

    for _ in 0..100 {
        v.push(());
    }

    same!(v.len(), 100);
}

#[test]
fn a_list_of_lists() {
    let v = list!(list!(1, 2), Vec::new(), list!(3));
    let w = v.clone();

    same!(v, w);
    assert!(v > list!(list!(1, 2)));
}

#[test(panic)]
fn an_index_behind_the_end() {
    let v = list!(1, 2);

    v[2];
}
