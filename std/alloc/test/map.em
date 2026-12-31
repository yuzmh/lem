use alloc::{format, vec, Map, Set, Str, Vec};
use core::hash::mix;
use drop::{counted, Counted};

#[test]
fn puts_and_finds() {
    let mut m = Map::<u32, u32>::new();

    assert!(m.empty() && m.get(&1u32) == None && m.remove(&1u32) == None);
    same!(m.put(1, 10), None);
    same!(m.put(2, 20), None);
    same!(m.put(1, 11), Some(10));
    same!(m.len(), 2);
    same!(m.get(&1u32), Some(&11));
    assert!(m.has(&2u32) && !m.has(&3u32));

    if let Some(x) = m.get_mut(&2u32) {
        *x += 1;
    }

    same!(m.remove(&2u32), Some(21));
    same!(m.remove(&2u32), None);
    same!(m.len(), 1);
}

#[test]
fn texts_as_keys() {
    let mut m = Map::<Str, u32>::new();

    for word in "a b c a b a".split(" ") {
        *m.or_put(Str::from(word), 0) += 1;
    }

    assert!(m.len() == 3 && m.get("a") == Some(&3) && m.get("b") == Some(&2) && !m.has("d"));
    same!(m.remove("c"), Some(1));

    let mut n = Map::<&str, u32>::new();

    n.put("x", 1);
    same!(n.get("x"), Some(&1));
}

// Compares with a list that says for each key whether it is there.
#[test]
fn map_like_a_list() {
    let mut m = Map::<u32, u64>::with(1);
    let mut there = Vec::repeat(None, 700);
    let mut count = 0usize;

    for step in 0u64..40000 {
        let r = mix(1, step);
        let key = (r % 700) as u32;
        let k = key as usize;

        // Removing is as common as adding, so chains of slots are broken and closed often.
        if r >> 32 & 1 == 0 {
            if there[k] == None {
                count += 1;
            }

            same!(m.put(key, step), there[k]);
            there[k] = Some(step);
        } else {
            if there[k] != None {
                count -= 1;
            }

            same!(m.remove(&key), there[k].take());
        }

        same!(m.len(), count);
    }

    for k in 0..700 {
        let key = k as u32;

        same!(m.get(&key).map(|x| *x), there[k]);
    }

    let mut seen = 0usize;

    for (key, value) in m.iter() {
        same!(there[*key as usize], Some(*value));
        seen += 1;
    }

    same!(seen, count);

    for k in 0..700 {
        let key = k as u32;

        if let Some(value) = m.get_mut(&key) {
            *value = 0;
        }
    }

    assert!(core::iter::all(m.values(), |x| *x == 0));
    same!(core::iter::count(m.keys()), count);
    m.clear();
    assert!(m.empty() && core::iter::count(m.keys()) == 0);
    m.put(3, 3);
    same!(m.len(), 1);
}

#[test]
fn maps_as_values() {
    let mut a = Map::<u32, u32>::new();
    let mut b = Map::with(100);

    for i in 0u32..50 {
        a.put(i, i);
        b.put(49 - i, 49 - i);
    }

    assert!(a == b && a.clone() == a && Map::<u8, u8>::default() == Map::new());
    b.put(0, 1);
    assert!(a != b);

    let mut one = Map::<u8, u8>::new();

    same!(*format!(one), *"{}");
    one.put(1, 2);
    same!(*format!(one), *"{1: 2}");
}

#[test]
fn keys_and_values_end_once() {
    let mut n = 0u32;
    let count = &mut n as *mut u32;

    {
        let mut m = Map::<u32, Counted>::new();

        for i in 0..100 {
            m.put(i, counted(count, i));
        }

        same!(n, 0);
        m.put(5, counted(count, 500));
        same!(n, 1);

        let gone = m.remove(&7u32);

        m.or_put(8, counted(count, 800));
        same!(n, 2);
        m.clear();
        same!(n, 101);
        m.put(1, counted(count, 1));
    }

    same!(n, 103);
}

#[test]
fn values_without_size() {
    let mut m = Map::<u8, ()>::new();

    for i in 0u32..300 {
        m.put(i as u8, ());
    }

    same!(m.len(), 256);
    assert!(m.remove(&7u8).some() && !m.has(&7u8));
}

#[test]
fn sets() {
    let mut s = Set::from(vec!(3u32, 1, 3, 2).each());

    assert!(s.len() == 3 && s.has(&1u32) && !s.has(&4u32));
    assert!(s.add(4) && !s.add(4));
    assert!(s.remove(&4u32) && !s.remove(&4u32));

    let mut sum = 0;

    for x in s.iter() {
        sum += *x;
    }

    same!(sum, 6);
    assert!(s.clone() == s && s != Set::default());
    s.clear();
    same!(*format!(s), *"{}");

    let mut names = Set::<Str>::new();

    names.add(Str::from("a"));
    assert!(names.has("a"));
    same!(*format!(names), *"{a}");
}
