// The lines of a text, which `memchr` of C finds fast.

#[when(libc)]
extern "C" {
    fn memchr(at: *const u8, byte: i32, size: usize) -> *const u8;
}

impl str {
    // The lines, without their ends. An end of the last line begins no new one.
    pub fn lines(&self) -> impl Iter<&str> {
        let mut from = 0usize;

        while from < self.len() {
            let rest = &self.bytes()[from..];
            let found = #[unsafe(ffi)]
            memchr(rest as *const u8, '\n', rest.len());
            let end = if found as usize == 0 {
                self.len()
            } else {
                from + (found as usize - rest as *const u8 as usize)
            };
            let cut = if end > from && self.bytes()[end - 1] == '\r' {
                end - 1
            } else {
                end
            };

            yield self.sub(from, cut);
            from = end + 1;
        }
    }
}
