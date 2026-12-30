// What slices and arrays can do. Sorting is in `sort`.

pub const fn first<T>(a: &[T]) -> Option<&T> {
    if a.len() == 0 {
        None
    } else {
        Some(&a[0])
    }
}

pub const fn last<T>(a: &[T]) -> Option<&T> {
    if a.len() == 0 {
        None
    } else {
        Some(&a[a.len() - 1])
    }
}

pub const fn get<T>(a: &[T], at: usize) -> Option<&T> {
    if at < a.len() {
        Some(&a[at])
    } else {
        None
    }
}

pub const fn getmut<T>(a: &mut [T], at: usize) -> Option<&mut T> {
    if at < a.len() {
        Some(&mut a[at])
    } else {
        None
    }
}

// The part before `at`, and the part from it on.
#[pre(at <= a.len())]
pub const fn splitat<T>(a: &[T], at: usize) -> (&[T], &[T]) {
    (&a[0..at], &a[at..a.len()])
}

#[pre(at <= a.len())]
pub const fn splitatmut<T>(a: &mut [T], at: usize) -> (&mut [T], &mut [T]) {
    let n = a.len();
    let all = a as *mut T;

    #[unsafe(mem)]
    (slice_mut(all, at), slice_mut(all.at(at), n - at))
}

// Parts of `size` elements. The last one may be shorter.
#[pre(size > 0)]
pub fn chunks<T>(a: &[T], size: usize) -> gen<&[T]> {
    let mut at = 0usize;

    while at < a.len() {
        let end = at + size.min(a.len() - at);

        yield &a[at..end];
        at = end;
    }
}

// All parts of `size` elements in a row.
#[pre(size > 0)]
pub fn windows<T>(a: &[T], size: usize) -> gen<&[T]> {
    if size > a.len() {
        return;
    }

    for at in 0..a.len() - size + 1 {
        yield &a[at..at + size];
    }
}

// The elements from the last one to the first one.
pub fn reversed<T>(a: &[T]) -> gen<&T> {
    let mut i = a.len();

    while i > 0 {
        i -= 1;
        yield &a[i];
    }
}

pub fn contains<T>(a: &[T], x: &T) -> bool {
    find(a, x).issome()
}

// The first index of an element that is equal to `x`.
pub fn find<T>(a: &[T], x: &T) -> Option<usize> {
    for i in 0..a.len() {
        if a[i] == *x {
            return Some(i);
        }
    }

    None
}

pub fn rfind<T>(a: &[T], x: &T) -> Option<usize> {
    let mut i = a.len();

    while i > 0 {
        i -= 1;

        if a[i] == *x {
            return Some(i);
        }
    }

    None
}

// The first index of an element that fits.
pub fn position<T, F: fn(&T) -> bool>(a: &[T], fits: F) -> Option<usize> {
    for i in 0..a.len() {
        if fits(&a[i]) {
            return Some(i);
        }
    }

    None
}

pub fn count<T, F: fn(&T) -> bool>(a: &[T], fits: F) -> usize {
    let mut n = 0usize;

    for x in a {
        if fits(x) {
            n += 1;
        }
    }

    n
}

pub fn startswith<T>(a: &[T], with: &[T]) -> bool {
    with.len() <= a.len() && a[0..with.len()] == *with
}

pub fn endswith<T>(a: &[T], with: &[T]) -> bool {
    with.len() <= a.len() && a[a.len() - with.len()..a.len()] == *with
}

// The smallest element, the first one if several are.
pub fn min<T>(a: &[T]) -> Option<&T> {
    let mut best = first(a)?;

    for x in a {
        if *x < *best {
            best = x;
        }
    }

    Some(best)
}

// The largest element, the last one if several are.
pub fn max<T>(a: &[T]) -> Option<&T> {
    let mut best = first(a)?;

    for x in a {
        if !(*x < *best) {
            best = x;
        }
    }

    Some(best)
}

pub fn fill<T: Copy>(a: &mut [T], x: T) {
    for place in a {
        *place = x;
    }
}

// Copies all of `from`, which has the same length.
#[pre(a.len() == from.len())]
pub fn copyfrom<T: Copy>(a: &mut [T], from: &[T]) {
    for i in 0..a.len() {
        a[i] = from[i];
    }
}

#[pre(i < a.len() && j < a.len())]
pub fn swap<T>(a: &mut [T], i: usize, j: usize) {
    let all = a as *mut T;

    #[unsafe(mem)]
    {
        let held = all.at(i).read();

        all.at(i).write(all.at(j).read());
        all.at(j).write(held);
    }
}

pub fn reverse<T>(a: &mut [T]) {
    let n = a.len();

    for i in 0..n / 2 {
        swap(a, i, n - 1 - i);
    }
}

// Moves the element at `by` to the front, and those before it to the end.
#[pre(by <= a.len())]
pub fn rotate<T>(a: &mut [T], by: usize) {
    let n = a.len();

    reverse(&mut a[0..by]);
    reverse(&mut a[by..n]);
    reverse(a);
}
