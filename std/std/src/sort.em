// Sorting: a quicksort without branches in its partition, which turns to a sort by heaps when
// its pivots are bad, so that the time is never more than n log n. `qsort` of C calls through a
// pointer for each comparison, which this inlines.

impl [T] {
    // Sorts from small to large. No memory is taken, and elements that are the same may change
    // places.
    pub fn sort(&mut self) {
        self.sort_by(|x: &T, y: &T| *x < *y);
    }

    // Sorts so that no element is `before` one in front of it.
    pub fn sort_by<F: fn(&T, &T) -> bool>(&mut self, before: F) {
        let n = self.len();

        if n < 2 {
            return;
        }

        // One pass over the elements: input in order, or in the opposite one, is done.
        let mut run = 1usize;
        let down = before(&self[1], &self[0]);

        while run < n && before(&self[run], &self[run - 1]) == down {
            run += 1;
        }

        if run == n {
            if down {
                self.reverse();
            }

            return;
        }

        quick(self as *mut T, n, &before, 2 * n.ilog2(), false);
    }

    pub fn is_sorted(&self) -> bool {
        for i in 1..self.len() {
            if self[i] < self[i - 1] {
                return false;
            }
        }

        true
    }
}

// `after_pivot` says that the element before `at` is a pivot, which no element here is below.
fn quick<T, F: fn(&T, &T) -> bool>(
    start: *mut T,
    length: usize,
    before: &F,
    depth: u32,
    after_pivot: bool,
) {
    let mut at = start;
    let mut n = length;
    let mut left = depth;
    let mut bounded = after_pivot;

    while n > 20 {
        if left == 0 {
            heap(at, n, before);
            return;
        }

        left -= 1;
        choose(at, n, before);

        // A pivot that is equal to the one before is the smallest value here: what is equal to
        // it is then done, and many equal elements cost one pass.
        #[unsafe(mem)]
        if bounded && !before(&*at.at(0 -% 1), &*at) {
            let p = partition(at, n, |x: &T, pivot: &T| !before(pivot, x));

            at = at.at(p + 1);
            n -= p + 1;
            continue;
        }

        let p = partition(at, n, |x: &T, pivot: &T| before(x, pivot));

        // The smaller part in a call, so that the stack stays small.
        #[unsafe(mem)]
        if p < n - 1 - p {
            quick(at, p, before, left, bounded);
            at = at.at(p + 1);
            n -= p + 1;
            bounded = true;
        } else {
            quick(at.at(p + 1), n - 1 - p, before, left, true);
            n = p;
        }
    }

    insert(at, n, before);
}

// Moves a pivot to the start: the median of three, or of nine for many elements.
#[pre(n > 20)]
fn choose<T, F: fn(&T, &T) -> bool>(at: *mut T, n: usize, before: &F) {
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
}

// Moves the elements that `low` takes to the front, behind them the pivot from the start, and
// returns where it lands. The loop moves each element whatever `low` says, and only counts by
// it, so the processor has no branch to guess.
#[pre(n > 1)]
fn partition<T, F: fn(&T, &T) -> bool>(at: *mut T, n: usize, low: F) -> usize {
    #[unsafe(mem)]
    {
        let rest = at.at(1);
        let count = n - 1;
        let gap = rest.read();
        let mut lows = 0usize;

        for r in 0..count - 1 {
            rest.at(r).write(rest.at(lows).read());
            rest.at(lows).write(rest.at(r + 1).read());
            lows += low(&*rest.at(lows), &*at) as usize;
        }

        rest.at(count - 1).write(rest.at(lows).read());
        rest.at(lows).write(gap);
        lows += low(&*rest.at(lows), &*at) as usize;

        exchange(at, 0, lows);
        lows
    }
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

// Moves the element at `top` down until no child is larger.
fn sink<T, F: fn(&T, &T) -> bool>(at: *mut T, top: usize, n: usize, before: &F) {
    let mut i = top;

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
