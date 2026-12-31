use core::fmt::decimal;

extern "C" {
    fn fwrite(p: *const u8, size: usize, n: usize, to: *mut u8) -> usize;
    fn fdopen(fd: i32, mode: *const u8) -> *mut u8;
}

#[inline]
fn out(to: *mut u8, x: &[u8]) {
    #[unsafe(ffi)]
    fwrite(x as *const u8, 1, x.len(), to);
}

fn main() {
    let to = #[unsafe(ffi)] fdopen(1, "w\0" as *const u8);

    for i in 0..1000000u32 {
        let mut d = [0u8; 20];
        let at = decimal(i as u64, &mut d);

        out(to, "line ".bytes());
        out(to, &d[at..]);
        out(to, " of the file\n".bytes());
        extern_flush(to);
    }

    extern_flush(to);
}

extern "C" {
    fn fflush(to: *mut u8) -> i32;
}

fn extern_flush(to: *mut u8) {
    #[unsafe(ffi)]
    fflush(to);
}
