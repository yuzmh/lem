#[test]
fn replacing_and_swapping() {
    let mut a = 1u32;
    let mut b = 2u32;

    same!(replace(&mut a, 5), 1);
    swap(&mut a, &mut b);
    same!(a, 2);
    same!(b, 5);
    same!(mem::take(&mut b), 5);
    same!(b, 0);
}

#[test]
fn aligning() {
    same!(mem::alignup(0, 8), 0);
    same!(mem::alignup(1, 8), 8);
    same!(mem::alignup(8, 8), 8);
    same!(mem::alignup(9, 1), 9);
}

#[test]
fn null_pointers() {
    assert!(ptr::isnull(ptr::null::<u32>()));
    assert!(ptr::isnull(ptr::nullmut::<u32>() as *const u32));
}

#[test]
fn copies_may_overlap() {
    let mut a = [1u32, 2, 3, 4, 5];
    let all = &mut a as *mut u32;

    #[unsafe(mem)]
    ptr::copy(all as *const u32, all.at(1), 4);
    same!(a, [1, 1, 2, 3, 4]);

    let all = &mut a as *mut u32;

    #[unsafe(mem)]
    ptr::copy(all.at(1) as *const u32, all, 4);
    same!(a, [1, 2, 3, 4, 4]);
}

#[test]
fn filling_and_swapping_areas() {
    let mut a = [0u32; 3];
    let mut b = [1u32, 2, 3];

    #[unsafe(mem)]
    ptr::fill(&mut a as *mut u32, 3, 9);
    same!(a, [9, 9, 9]);

    #[unsafe(mem)]
    ptr::swap(&mut a as *mut u32, &mut b as *mut u32, 3);
    same!(a, [1, 2, 3]);
    same!(b, [9, 9, 9]);
}

struct Counter {
    at: *mut u32,
}

impl Drop for Counter {
    fn drop(&mut self) {
        #[unsafe(mem)]
        {
            *self.at += 1;
        }
    }
}

// Ends the values of an array that nothing else ends, as an owner of raw memory does.
fn endall(at: *mut Counter) {
    #[unsafe(mem)]
    ptr::dropall(at, 2);
}

#[test]
fn ending_values_in_place() {
    let mut n = 0u32;
    let count = &mut n as *mut u32;
    let mut a = [Counter { at: count }, Counter { at: count }];

    endall(&mut a as *mut Counter);
    same!(
        #[unsafe(mem)]
        *count,
        2
    );
}
