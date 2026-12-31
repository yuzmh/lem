extern "C" {
    fn dprintf(fd: i32, f: *const u8, ...) -> i32;
}

fn main() {
    for i in 0..1000000u32 {
        #[unsafe(ffi)]
        dprintf(1, "line %u of the file\n\0" as *const u8, i);
    }
}
