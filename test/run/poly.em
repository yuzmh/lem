// Types and values in <>.

trait Area {
    fn area(&self) -> u32;

    fn twice(&self) -> u32 {
        self.area() * 2
    }
}

struct Square {
    side: u32,
}

struct Rect {
    w: u32,
    h: u32,
}

impl Area for Square {
    fn area(&self) -> u32 {
        self.side * self.side
    }
}

impl Area for Rect {
    fn area(&self) -> u32 {
        self.w * self.h
    }

    fn twice(&self) -> u32 {
        1
    }
}

impl Area for u32 {
    fn area(&self) -> u32 {
        *self
    }
}

fn total<A: Area, B: Area>(a: &A, b: &B) -> u32 {
    a.area() + b.twice()
}

fn max<T: Copy>(a: T, b: T) -> T {
    if a > b {
        a
    } else {
        b
    }
}

struct Grid<T, W: usize, H: usize> {
    cells: [[T; W]; H],
}

type Below<N: usize> = usize where self < N;

impl Grid<T, W, H> {
    #[no_panic]
    fn at(&self, x: Below<W>, y: Below<H>) -> &T {
        &self.cells[y][x]
    }

    const fn size() -> usize {
        W * H
    }
}

#[test]
fn traits() {
    assert!(total(&Square { side: 3 }, &Rect { w: 1, h: 2 }) == 10);
    assert!(total(&Rect { w: 4, h: 2 }, &Square { side: 3 }) == 26);
    assert!(total(&5u32, &6u32) == 17);
}

#[test]
fn values() {
    assert!(max(3, 9) == 9);
    assert!(max(2.5, 1.5) == 2.5);
    assert!(max::<u8>(1, 2) == 2);

    let g = Grid::<u8, 3, 2> {
        cells: [[1, 2, 3], [4, 5, 6]],
    };

    assert!(*g.at(2, 1) == 6);
    assert!(Grid::<u8, 3, 2>::size() == 6);
    assert!(size_of::<Grid<u16, 5, 5>>() == 50);
}

fn many<N: usize>(a: [u32; N]) -> usize {
    N + a[0] as usize
}

fn lent<N: usize>(a: &[u64; N], b: &mut [u8; N]) -> usize {
    b[0] += 1;
    N + a[1] as usize
}

#[test]
fn lengths_told() {
    assert!(many([1, 2, 3]) == 4 && many([7; 2]) == 9);
    assert!(lent(&[1, 2, 3], &mut [1, 2, 3]) == 5);
}
