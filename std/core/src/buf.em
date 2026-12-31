use fmt::Write;

// A text of up to `N` bytes on the stack. What does not fit is cut off, between two characters.
pub struct Buf<N: usize> {
    // Only the first `n` bytes are set, and they are UTF-8.
    all: [u8; N],
    n: usize,
    cut: bool,
}

impl Buf<N> {
    pub const fn new() -> Self {
        Self {
            all: #[unsafe(mem)] __unset::<[u8; N]>(),
            n: 0,
            cut: false,
        }
    }

    pub const fn bytes(&self) -> &[u8] {
        &self.all[..self.n]
    }

    pub const fn text(&self) -> &str {
        #[unsafe(mem)]
        __text(self.bytes())
    }

    pub const fn cut(&self) -> bool {
        self.cut
    }

    pub const fn clear(&mut self) {
        self.n = 0;
        self.cut = false;
    }
}

impl Write for Buf<N> {
    fn write(&mut self, text: &str) {
        if self.cut {
            return;
        }

        let mut n = text.len();

        if n > N - self.n {
            self.cut = true;
            n = N - self.n;

            while !text.boundary(n) {
                n -= 1;
            }
        }

        #[unsafe(mem)]
        __copy(text.bytes() as *const u8, (&mut self.all as *mut u8).at(self.n), n);
        self.n += n;
    }
}
