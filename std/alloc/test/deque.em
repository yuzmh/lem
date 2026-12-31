use alloc::{format, Deque, Vec};
use core::hash::mix;
use drop::{counted, Counted};

#[test]
fn both_ends() {
    let mut q = Deque::<u32>::new();

    assert!(q.empty() && q.pop() == None && q.pop_front() == None && q.first() == None);
    q.push(2);
    q.push_front(1);
    q.push(3);
    assert!(q.len() == 3 && q[0] == 1 && q[2] == 3 && q.first() == Some(&1));
    same!(q.last(), Some(&3));
    q[1] = 5;
    same!(q.get(1), Some(&5));
    same!(q.get(3), None);
    same!(*format!(q), *"[1, 5, 3]");
    same!(q.pop_front(), Some(1));
    same!(q.pop(), Some(3));
    assert!(q.clone().len() == 1 && Deque::<u8>::default().empty());
}

// Compares with a list, so that the ring turns around its end and grows from each position.
#[test]
fn like_a_list() {
    let mut q = Deque::<u64>::new();
    let mut all = Vec::<u64>::new();

    for step in 0u64..20000 {
        match mix(2, step) % 7 {
            0 | 1 => {
                q.push(step);
                all.push(step);
            },
            2 | 3 => {
                q.push_front(step);
                all.insert(0, step);
            },
            4 => same!(q.pop(), all.pop()),
            5 => {
                let want = if all.empty() { None } else { Some(all.remove(0)) };

                same!(q.pop_front(), want);
            },
            _ => {
                if step % 100 == 0 {
                    q.clear();
                    all.clear();
                }
            },
        }

        same!(q.len(), all.len());

        if all.len() > 0 {
            let i = step as usize % all.len();

            same!(q[i], all[i]);
        }
    }

    let mut i = 0usize;

    for x in q.iter() {
        same!(*x, all[i]);
        i += 1;
    }

    same!(i, all.len());
}

#[test]
fn values_end_once() {
    let mut n = 0u32;
    let count = &mut n as *mut u32;

    {
        let mut q = Deque::<Counted>::with(2);

        for i in 0..20 {
            q.push_front(counted(count, i));
        }

        let gone = q.pop();

        same!(n, 0);
    }

    same!(n, 20);
}

#[test]
fn values_without_size() {
    let mut q = Deque::<()>::new();

    for i in 0..100 {
        q.push(());
        q.push_front(());
    }

    same!(q.len(), 200);
    assert!(q.pop().some() && q.pop_front().some());
}

#[test(panic)]
fn past_the_end() {
    let mut q = Deque::<u8>::new();

    q.push(1);
    q[core::mem::keep(1)];
}
