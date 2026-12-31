use core::mem::{align_up, keep, take};

#[test]
fn sizes() {
    same!(size_of::<u8>(), 1);
    same!(size_of::<[u32; 4]>(), 16);
    same!(align_of::<u64>(), align_of::<[u64; 3]>());
    same!(size_of::<()>(), 0);
    same!(align_up(0, 8), 0);
    same!(align_up(1, 8), 8);
    same!(align_up(16, 8), 16);
}

#[test]
fn moving() {
    let mut a = 1;
    let mut b = 2;

    swap(&mut a, &mut b);
    assert!(a == 2 && b == 1);
    same!(replace(&mut a, 5), 2);
    same!(take(&mut a), 5);
    same!(a, 0);
    same!(keep(b), 1);
}

#[test]
fn pointers() {
    let mut a = [1u32, 2, 3, 4, 5];
    let p = &mut a as *mut u32;

    assert!(core::ptr::is_null(core::ptr::null::<u8>()) && !core::ptr::is_null(p));

    // The areas may overlap.
    #[unsafe(mem)]
    core::ptr::copy(p as *const u32, p.at(1), 4);

    assert!(a == [1, 1, 2, 3, 4]);

    #[unsafe(mem)]
    core::ptr::copy(p.at(1) as *const u32, p, 4);

    assert!(a == [1, 2, 3, 4, 4]);

    let all = #[unsafe(mem)] slice_of(p as *const u32, 2);

    same!(all.len(), 2);
}

struct Bell {
    count: *mut u32,
}

impl Drop for Bell {
    fn drop(&mut self) {
        #[unsafe(mem)]
        {
            *self.count += 1;
        }
    }
}

#[test]
fn what_is_dropped() {
    let mut n = 0u32;
    let mut all = [Some(Bell { count: &mut n as *mut u32 }), None];

    {
        let gone = all[0].take();
    }

    same!(n, 1);
}
