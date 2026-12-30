// Sorting and searching. No memory is taken, and elements that are the same may change places.

// Sorts from small to large.
pub fn sort<T>(a: &mut [T]) {
    sortby(a, |x: &T, y: &T| *x < *y);
}

// Sorts so that no element is `before` one in front of it.
pub fn sortby<T, F: fn(&T, &T) -> bool>(a: &mut [T], before: F) {
    let n = a.len();

    if n < 2 {
        return;
    }

    // One pass over the elements: input in order, or in the opposite one, is done.
    let mut run = 1usize;
    let down = before(&a[1], &a[0]);

    while run < n && before(&a[run], &a[run - 1]) == down {
        run += 1;
    }

    if run == n {
        if down {
            slice::reverse(a);
        }

        return;
    }

    quick(a as *mut T, n, &before, 2 * n.ilog2());
}

pub fn issorted<T>(a: &[T]) -> bool {
    for i in 1..a.len() {
        if a[i] < a[i - 1] {
            return false;
        }
    }

    true
}

// Searches a sorted slice. `Ok` has the index of an equal element, and `Err` the index at which
// `x` could be put.
pub fn search<T>(a: &[T], x: &T) -> Result<usize, usize> {
    searchby(a, |y: &T| {
        if *y < *x {
            Less
        } else if *x < *y {
            Greater
        } else {
            Same
        }
    })
}

// The same, with `compare` telling how an element stands to what is searched.
pub fn searchby<T, F: fn(&T) -> Ordering>(a: &[T], compare: F) -> Result<usize, usize> {
    let mut low = 0usize;
    let mut high = a.len();

    while low < high {
        let middle = low + (high - low) / 2;

        match compare(&a[middle]) {
            Less => low = middle + 1,
            Greater => high = middle,
            Same => return Ok(middle),
        }
    }

    Err(low)
}

// Quicksort, which turns to a sort by heaps when its pivots are bad, so that the time is never
// more than n log n.
fn quick<T, F: fn(&T, &T) -> bool>(start: *mut T, length: usize, before: &F, depth: u32) {
    let mut at = start;
    let mut n = length;
    let mut left = depth;

    while n > 20 {
        if left == 0 {
            heap(at, n, before);
            return;
        }

        left -= 1;

        let p = partition(at, n, before);

        // The smaller part in a call, so that the stack stays small.
        #[unsafe(mem)]
        if p < n - 1 - p {
            quick(at, p, before, left);
            at = at.at(p + 1);
            n -= p + 1;
        } else {
            quick(at.at(p + 1), n - 1 - p, before, left);
            n = p;
        }
    }

    insert(at, n, before);
}

fn insert<T, F: fn(&T, &T) -> bool>(at: *mut T, n: usize, before: &F) {
    for i in 1..n {
        #[unsafe(mem)]
        {
            if !before(&*at.at(i), &*at.at(i - 1)) {
                continue;
            }

            let x = at.at(i).read();
            let mut j = i;

            loop {
                at.at(j).write(at.at(j - 1).read());
                j -= 1;

                if j == 0 || !before(&x, &*at.at(j - 1)) {
                    break;
                }
            }

            at.at(j).write(x);
        }
    }
}

fn exchange<T>(at: *mut T, i: usize, j: usize) {
    #[unsafe(mem)]
    {
        let held = at.at(i).read();

        at.at(i).write(at.at(j).read());
        at.at(j).write(held);
    }
}

// Puts the second of three elements into the middle one.
fn median<T, F: fn(&T, &T) -> bool>(at: *mut T, a: usize, b: usize, c: usize, before: &F) {
    #[unsafe(mem)]
    {
        if before(&*at.at(b), &*at.at(a)) {
            exchange(at, a, b);
        }

        if before(&*at.at(c), &*at.at(b)) {
            exchange(at, b, c);

            if before(&*at.at(b), &*at.at(a)) {
                exchange(at, a, b);
            }
        }
    }
}

// Splits at a pivot, and returns where it lands: nothing before it is larger, and nothing
// behind it smaller.
#[pre(n > 20)]
fn partition<T, F: fn(&T, &T) -> bool>(at: *mut T, n: usize, before: &F) -> usize {
    let middle = n / 2;

    if n > 128 {
        let step = n / 8;

        median(at, 0, step, 2 * step, before);
        median(at, middle - step, middle, middle + step, before);
        median(at, n - 1 - 2 * step, n - 1 - step, n - 1, before);
        median(at, step, middle, n - 1 - step, before);
    } else {
        median(at, 0, middle, n - 1, before);
    }

    exchange(at, 0, middle);

    let mut i = 1usize;
    let mut j = n - 1;

    loop {
        #[unsafe(mem)]
        {
            while i <= j && before(&*at.at(i), &*at) {
                i += 1;
            }

            while j > 0 && before(&*at, &*at.at(j)) {
                j -= 1;
            }
        }

        if i >= j {
            break;
        }

        exchange(at, i, j);
        i += 1;
        j -= 1;
    }

    exchange(at, 0, j);
    j
}

fn heap<T, F: fn(&T, &T) -> bool>(at: *mut T, n: usize, before: &F) {
    let mut start = n / 2;

    while start > 0 {
        start -= 1;
        sink(at, start, n, before);
    }

    let mut end = n;

    while end > 1 {
        end -= 1;
        exchange(at, 0, end);
        sink(at, 0, end, before);
    }
}

// Moves the element at `root` down until no child is larger.
fn sink<T, F: fn(&T, &T) -> bool>(at: *mut T, root: usize, n: usize, before: &F) {
    let mut i = root;

    loop {
        let mut child = 2 * i + 1;

        if child >= n {
            return;
        }

        #[unsafe(mem)]
        {
            if child + 1 < n && before(&*at.at(child), &*at.at(child + 1)) {
                child += 1;
            }

            if !before(&*at.at(i), &*at.at(child)) {
                return;
            }
        }

        exchange(at, i, child);
        i = child;
    }
}
