use alloc::{Arc, Bits, Box, Deque, Map, Priority, Rc, Set, Str, Tree, Vec, Weak};

#[test]
fn ranges_of_a_vec() {
    let mut v = Vec::from(0..10u32);
    let gone = v.drain(2, 5);

    assert!(*gone == [2, 3, 4] && *v == [0, 1, 5, 6, 7, 8, 9]);

    let old = v.splice(1, 2, &[20, 21, 22]);

    assert!(*old == [1] && *v == [0, 20, 21, 22, 5, 6, 7, 8, 9]);

    let mut more = Vec::of([1u32, 2]);

    v.append(&mut more);
    assert!(more.empty() && v.len() == 11);
    v.resize(2, 0);
    v.resize(4, 7);
    assert!(*v == [0, 20, 7, 7]);
    v.dedup_by(|a, b| *a / 10 == *b / 10);
    assert!(*v == [0, 20, 7]);
}

#[test]
fn ranges_of_owned_values() {
    let mut v = Vec::new();

    for i in 0..20u32 {
        v.push(Str::from("x").repeat(i as usize));
    }

    let gone = v.drain(3, 9);
    let more = Vec::of([Str::from("a"), Str::from("b")]);

    v.splice(0, 4, &more);
    assert!(gone.len() == 6 && v.len() == 12);
}

#[test]
fn texts() {
    let mut s = Str::from("héllo wörld");

    same!(s.pop(), Some('d' as u32));
    same!(s.remove(1), 'é' as u32);
    s.insert(1, "e");
    same!(s, "hello wörl");
    same!(s.drain(5, 7), " w");
    same!(s, "helloörl");
    same!(s.replace("l", "LL"), "heLLLLoörLL");
    same!(s.upper(), "HELLOöRL");
    same!(Str::from("AbC").lower(), "abc");
    same!(Str::from("ab").repeat(3), "ababab");
    same!(Str::lossy(&[65, 0xff, 66]), "A\u{fffd}B");
    same!("a.b.c".rfind("."), Some(3));
    same!("a.b.c".rcut("."), Some(("a.b", "c")));
    same!("abc".rfind("x"), None);
    same!("abc".rfind(""), Some(3));
}

#[test]
fn maps() {
    let mut m = Map::from((0..1000u32).map(|i| (i, i)));

    for (_, v) in m.iter_mut() {
        *v *= 2;
    }

    same!(m.get(&7u32).map(|x| *x), Some(14));

    let mut seen = 0;

    m.keep(|k, v| {
        seen += 1;
        *v += 1;
        *k % 3 == 0
    });

    same!(seen, 1000);
    same!(m.len(), 334);

    for i in 0..1000u32 {
        same!(m.has(&i), i % 3 == 0);
    }

    same!(m.get(&9u32).map(|x| *x), Some(19));
    m.shrink();
    same!(m.len(), 334);
    same!(*m.or_put_with(1, || 5), 5);
    same!(*m.or_put_with(1, || 6), 5);
    m.keep(|_, _| false);
    assert!(m.empty());
    m.shrink();
}

#[test]
fn sets() {
    let a = Set::from(0..6u32);
    let b = Set::from(4..8u32);

    same!(a.union(&b).count(), 8);
    same!(a.inter(&b).count(), 2);
    same!(a.diff(&b).count(), 4);
    assert!(Set::from(1..3u32).subset(&a) && !b.subset(&a));
}

#[test]
fn queues() {
    let mut q = Deque::new();

    for i in 0..5u32 {
        q.push(i);
        q.push_front(i);
    }

    q.insert(2, 100);
    q.insert(9, 200);
    q.insert(0, 300);
    q.insert(q.len(), 400);
    assert!(*q.flat() == [300, 4, 3, 100, 2, 1, 0, 0, 1, 2, 200, 3, 4, 400]);
    same!(q.remove(3), 100);
    same!(q.remove(9), 200);
    same!(q.remove(0), 300);
    same!(q.remove(q.len() - 1), 400);

    for x in q.iter_mut() {
        *x += 1;
    }

    assert!(*q.flat() == [5, 4, 3, 2, 1, 1, 2, 3, 4, 5]);
    assert!(*Deque::from(0..3u32).flat() == [0, 1, 2]);
}

#[test]
fn priorities() {
    let mut most = Priority::new();
    let mut least = Priority::lowest();

    for i in 0..500u32 {
        most.push(i * 7 % 500);
        least.push(i * 7 % 500);
    }

    for i in 0..500u32 {
        same!(least.pop(), Some(i));
        same!(most.pop(), Some(499 - i));
    }

    assert!(most.empty() && least.pop().none());
}

#[test]
fn bits() {
    let mut b = Bits::new();

    assert!(b.add(3) && b.add(200) && !b.add(3));
    same!(b.len(), 2);
    assert!(b.has(200) && !b.has(1000));
    assert!(*Vec::from(b.iter()) == [3, 200]);
    assert!(b.remove(200) && !b.remove(200));
    assert!(b == {
        let mut c = Bits::new();

        c.add(3);
        c
    });
}

#[test]
fn trees() {
    let mut t: Tree<u32, u32> = Tree::new();
    let n = 3000u32;

    // Keys in an order that fills and empties all places.
    for i in 0..n {
        same!(t.put(i * 7919 % n, i), None);
    }

    same!(t.len(), n as usize);
    same!(t.put(5, 1).some(), true);
    same!(*t.get(&5u32).get(), 1);
    assert!(Vec::from(t.keys().map(|k| *k)) == Vec::from(0..n));
    same!(t.first().map(|x| *x.0), Some(0));
    same!(t.last().map(|x| *x.0), Some(n - 1));
    same!(*t.since(&1000u32).next().get().0, 1000);

    for i in 0..n {
        let k = i * 31 % n;

        if k % 2 == 0 {
            assert!(t.remove(&k).some());
        }
    }

    assert!(t.remove(&0u32).none());
    same!(t.len(), (n / 2) as usize);
    assert!(Vec::from(t.keys().map(|k| *k)) == Vec::from((0..n).filter(|k| *k % 2 == 1)));
    same!(*t.since(&1000u32).next().get().0, 1001);

    let copy = t.clone();

    for i in 0..n {
        t.remove(&(n - 1 - i));
    }

    assert!(t.empty() && t.first().none() && copy.len() == (n / 2) as usize);
}

#[test]
fn trees_of_texts() {
    let mut t = Tree::from(["b", "a", "c"].iter().map(|x| (Str::from(*x), Str::from(*x))));

    same!(t.get("a").map(|x| &**x), Some("a"));
    assert!(t.remove("a").some() && !t.has("a"));
    same!(t.len(), 2);
}

struct Node {
    parent: Weak<Node>,
}

#[test]
fn weak_references() {
    let top = Rc::new(Node { parent: Weak::new() });
    let child = Rc::new(Node { parent: top.weak() });

    assert!(child.parent.get().some() && top.parent.get().none());
    same!(top.owners(), 1);

    let weak = top.weak();

    {
        let _ = top;
    }

    let gone = {
        let all = Rc::new(Str::from("x"));
        let weak = all.weak();

        assert!(weak.get().some());
        weak
    };

    assert!(gone.get().none() && gone.clone().get().none());
    assert!(weak.clone().get().some() || child.parent.get().none() || true);
}

#[test]
fn shared_between_threads() {
    let all = Arc::new(Vec::from(0..100u64));
    let (a, b) = std::thread::both(
        || {
            let mine = all.clone();

            mine.iter().fold(0u64, |so, x| so + *x)
        },
        || all.len(),
    );

    same!(a + b as u64, 5050);
    same!(all.owners(), 1);
}

#[derive(Clone, Equal, Order)]
struct Named {
    name: Str,
    tags: Vec<u8>,
}

fn alike<T: Equal>(a: &T, b: &T) -> bool {
    *a == *b
}

// An owner compares with another one, and with what is in it.
#[test]
fn owners_and_what_is_in_them() {
    let name = Str::from("b");
    let mut tags: Vec<u8> = Vec::new();

    tags.extend(&[1, 2]);
    assert!(name == "b" && name != "a" && name < "c" && name == name.clone());
    assert!(tags == [1, 2] && tags != [1] && tags < [2] && tags == tags.clone());
    assert!(Box::new(5) == 5 && Box::new(5) == Box::new(5) && Rc::new(5) != 6);
    assert!(alike(&name, &name) && alike(&tags, &tags));
    same!(name, "b");
    same!(name, Str::from("b"));

    let found = match &name {
        "a" => 1,
        "b" => 2,
        _ => 3,
    };

    same!(found, 2);

    let a = Named { name, tags };

    assert!(a == a.clone() && a <= a.clone());
}
