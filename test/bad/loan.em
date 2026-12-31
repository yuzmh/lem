// What the containers of `alloc` lend keeps them borrowed, and what they hold keeps its owner.

use alloc::{Deque, Map, Set, Str};

fn a_value_of_a_map() {
    let mut m = Map::<u32, Str>::new();
    let held = m.get(&1u32);

    m.put(2, Str::new()); //! cannot change, because it is borrowed
    println!(held);
}

fn a_value_to_change() {
    let mut m = Map::<u32, u32>::new();
    let a = m.or_put(1, 1);
    let b = m.or_put(2, 2); //! cannot change, because it is borrowed with &mut

    *a += *b;
}

fn while_a_map_is_read() {
    let mut m = Map::<u32, u32>::new();

    for (key, value) in m.iter() {
        m.put(*key + 1, *value); //! cannot change, because it is borrowed
    }
}

fn while_a_set_is_read() {
    let mut s = Set::<Str>::new();
    let mut held = None;

    for x in s.iter() {
        held = Some(x);
    }

    s.clear(); //! cannot change, because it is borrowed
    println!(held);
}

fn a_value_of_a_queue() {
    let mut q = Deque::<Str>::new();

    q.push(Str::new());

    let first = &q[0];

    q.push(Str::new()); //! cannot change, because it is borrowed
    println!(first);
}

fn what_a_map_holds() {
    let mut m = Map::<u32, &u32>::new();

    {
        let x = 1u32;

        m.put(1, &x);
    } //! cannot end here, because it is borrowed

    println!(m.get(&1u32));
}

fn what_a_queue_gave() {
    let mut q = Deque::<&u32>::new();
    let held;

    {
        let x = 1u32;

        q.push(&x);
        held = q.pop();
    } //! cannot end here, because it is borrowed

    println!(held);
}
