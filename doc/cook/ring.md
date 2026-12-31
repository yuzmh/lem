# A queue in a ring

A queue of fixed size uses an array as a circle: after the last place comes the first one again.

## The fields

`from` is where the oldest element is, and `len` how many there are. `Below<N>` is a
[refinement](../tour/refine.md): a `usize` below `N`, so `from` is always a valid place.

```text
type Below<N: usize> = usize where self < N;

struct Ring<T, N: usize> {
    all: [T; N],
    from: Below<N>,
    len: usize,
}
```

## put and take

`put` writes behind the last element, at `(from + len) % N`, which wraps around. `take` returns a
reference to the oldest one and moves `from` forward.

## The whole program

```rust
type Below<N: usize> = usize where self < N;

struct Ring<T, N: usize> {
    all: [T; N],
    from: Below<N>,
    len: usize,
}

impl Ring<T, N> {
    fn put(&mut self, x: T) -> bool {
        if self.len == N {
            return false;
        }

        self.all[(self.from + self.len) % N] = x;
        self.len += 1;

        true
    }

    fn take(&mut self) -> Option<&T> {
        if self.len == 0 {
            return None;
        }

        let at = self.from;

        self.from = (at + 1) % N;
        self.len -= 1;

        Some(&self.all[at])
    }
}

#[test]
fn turns() {
    let mut r = Ring::<u8, 3> { all: [0; 3], from: 0, len: 0 };
    let mut sum = 0u32;

    for i in 1u8..=5 {
        assert!(r.put(i));

        if let Some(x) = r.take() {
            sum += *x as u32;
        }
    }

    assert!(sum == 15 && r.put(1) && r.put(2) && r.put(3) && !r.put(4));
}
```

The loop puts and takes five values through three places. At the end, the ring is full after three
more `put`s, and the fourth says `false`. For a queue that grows, take a [`Deque`](../cask/maps.md).
