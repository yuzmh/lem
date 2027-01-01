// Memory that is read twice: what is proven about it, and what must be asked again.

use core::mem::keep;

#[inv(self.len <= self.cap)]
struct List {
    at: *mut u32,
    len: usize,
    cap: usize,
}

impl List {
    #[no_panic]
    fn push(&mut self, x: u32) -> bool {
        if self.len < self.cap {
            #[unsafe(mem)]
            self.at.at(self.len).write(x);
            self.len += 1;
            true
        } else {
            false
        }
    }

    #[no_panic]
    fn pop(&mut self) -> u32 {
        if self.len == 0 {
            return 0;
        }

        self.len -= 1;

        #[unsafe(mem)]
        self.at.at(self.len).read()
    }
}

#[test]
fn lists_know_their_room() {
    let mut all = [0u32; 2];
    let mut l = List { at: &mut all as *mut u32, len: 0, cap: 2 };

    assert!(l.push(3) && l.push(4) && !l.push(5));
    assert!(l.pop() == 4 && l.pop() == 3 && l.pop() == 0);
}

struct Pair {
    a: usize,
    b: usize,
}

#[inline(never)]
fn grow(p: &mut Pair) {
    p.a += 10;
}

#[inline(never)]
fn by_call(p: &mut Pair, all: &[u8; 4]) -> u8 {
    if p.a < 4 {
        grow(p);
        all[p.a]
    } else {
        0
    }
}

#[test(panic)]
fn a_call_changes_it() {
    by_call(&mut Pair { a: 1, b: 0 }, &[1, 2, 3, 4]);
}

#[inline(never)]
fn by_part(p: &mut Pair, all: &[u8; 4]) -> u8 {
    if p.a < 4 {
        let r = &mut p.a;

        *r = keep(9);
        all[p.a]
    } else {
        0
    }
}

#[test(panic)]
fn a_reference_changes_it() {
    by_part(&mut Pair { a: 1, b: 0 }, &[1, 2, 3, 4]);
}

#[inline(never)]
fn by_pointer(p: &mut Pair, all: &[u8; 4]) -> u8 {
    let at = &mut p.a as *mut usize;

    if p.a < 4 {
        #[unsafe(mem)]
        at.write(keep(7));
        all[p.a]
    } else {
        0
    }
}

#[test(panic)]
fn a_pointer_changes_it() {
    by_pointer(&mut Pair { a: 1, b: 0 }, &[1, 2, 3, 4]);
}

#[inline(never)]
fn by_whole(p: &mut Pair, q: Pair, all: &[u8; 4]) -> u8 {
    if p.a < 4 {
        *p = q;
        all[p.a]
    } else {
        0
    }
}

#[test(panic)]
fn the_whole_changes_it() {
    by_whole(&mut Pair { a: 1, b: 0 }, Pair { a: 8, b: 0 }, &[1, 2, 3, 4]);
}

#[inline(never)]
fn by_loop(p: &mut Pair, all: &[u8; 4]) -> u32 {
    let mut sum = 0u32;

    for _ in 0..3u32 {
        if p.a < 4 {
            sum += all[p.a] as u32;
        }

        p.a += 2;
        sum += all[p.a] as u32;
    }

    sum
}

#[test(panic)]
fn a_loop_changes_it() {
    by_loop(&mut Pair { a: 0, b: 0 }, &[1, 2, 3, 4]);
}

#[inline(never)]
fn by_index(n: &mut [usize; 4], i: usize, j: usize, all: &[u8; 4]) -> u8 {
    if i < 4 && j < 4 && n[i] < 4 {
        n[j] = keep(100);
        all[n[i]]
    } else {
        0
    }
}

#[test(panic)]
fn an_element_changes_it() {
    by_index(&mut [0; 4], 2, 2, &[1, 2, 3, 4]);
}

#[inline(never)]
fn others_stay(p: &mut Pair, q: &mut Pair, all: &[u8; 4]) -> u8 {
    if p.a < 4 {
        q.a = 50;
        p.b = 60;
        all[p.a]
    } else {
        0
    }
}

#[test]
fn what_is_apart_stays() {
    assert!(others_stay(&mut Pair { a: 2, b: 0 }, &mut Pair { a: 0, b: 0 }, &[1, 2, 3, 4]) == 3);
}

struct Own {
    at: *mut usize,
    n: usize,
}

#[test(panic)]
fn a_pointer_to_its_own_struct() {
    let all = [1u8; 4];
    let mut x = Own { at: 0usize as *mut usize, n: keep(1) };

    x.at = &mut x.n as *mut usize;

    if x.n < 4 {
        #[unsafe(mem)]
        x.at.write(keep(9));
        all[x.n];
    }
}

struct Node {
    next: *mut Node,
    n: usize,
}

#[inline(never)]
fn around(p: *mut Node, all: &[u8; 4]) -> u8 {
    #[unsafe(mem)]
    {
        if (*p).n < 4 {
            (*(*p).next).n = 9;
            all[(*p).n]
        } else {
            0
        }
    }
}

#[test(panic)]
fn a_list_that_is_a_circle() {
    let mut x = Node { next: 0usize as *mut Node, n: 1 };
    let at = &mut x as *mut Node;

    #[unsafe(mem)]
    {
        (*at).next = at;
        around(at, &[1, 2, 3, 4]);
    }
}

#[inline(never)]
fn step(i: &mut usize) {
    *i += 1;
}

#[test(panic)]
fn the_number_of_an_element_changes() {
    let all = [1u8; 4];
    let n = [keep(1usize), keep(20)];
    let mut i = 0usize;

    if n[i] < 4 {
        step(&mut i);
        all[n[i]];
    }
}

#[test(panic)]
fn a_reference_goes_elsewhere() {
    let all = [1u8; 4];
    let mut a = Pair { a: keep(1), b: 0 };
    let mut b = Pair { a: keep(9), b: 0 };
    let mut p = &mut a;

    if p.a < 4 {
        p = &mut b;
        all[p.a];
    }
}
