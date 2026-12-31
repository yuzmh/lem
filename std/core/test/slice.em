#[test]
fn ends_and_elements() {
    let a = [1, 2, 3];
    let none: [i32; 0] = [];

    same!(a.first(), Some(&1));
    same!(a.last(), Some(&3));
    same!(a.get(1), Some(&2));
    same!(a.get(3), None);
    assert!(none.first() == None && none.last() == None && none.is_empty() && !a.is_empty());
}

#[test]
fn finding() {
    let a = [5u32, 7, 5, 9];

    same!(a.find(&5), Some(0));
    same!(a.find(&8), None);
    assert!(a.contains(&9) && !a.contains(&1));
    same!(a.position(|x| *x > 6), Some(1));
    assert!(a.starts_with(&[5, 7]) && a.ends_with(&[5, 9]) && !a.starts_with(&[7]));
    same!(a.min(), Some(&5));
    same!(a.max(), Some(&9));
}

#[test]
fn changing() {
    let mut a = [1, 2, 3, 4, 5];

    a.reverse();
    assert!(a == [5, 4, 3, 2, 1]);
    a.swap(0, 4);
    assert!(a == [1, 4, 3, 2, 5]);

    if let Some(x) = a.get_mut(1) {
        *x = 9;
    }

    same!(a[1], 9);

    {
        let (left, right) = a.split_at_mut(2);

        left[0] = right[0];
    }

    same!(a[0], 3);
    a[1..].fill(0);
    assert!(a == [3, 0, 0, 0, 0]);
    a[..2].copy_from(&[8, 7]);
    assert!(a == [8, 7, 0, 0, 0]);
}

#[test]
fn in_parts() {
    let a = [1u32, 2, 3, 4, 5];
    let mut sum = 0;

    for part in a.chunks(2) {
        sum = sum * 10 + part.len() as u32;
    }

    same!(sum, 221);
    sum = 0;

    for w in a.windows(4) {
        sum = sum * 10 + w[0];
    }

    same!(sum, 12);
    same!(core::iter::count(a.windows(6)), 0);
}

#[test]
fn searching() {
    let a = [1, 3, 5, 7, 9];
    let none: [i32; 0] = [];

    same!(a.search(&1), Ok(0));
    same!(a.search(&9), Ok(4));
    same!(a.search(&0), Err(0));
    same!(a.search(&6), Err(3));
    same!(a.search(&10), Err(5));
    same!(none.search(&1), Err(0));
    same!(a.search_by(|x| *x / 2 <=> 2), Ok(2));
}
