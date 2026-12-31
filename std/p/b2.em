extern "C" {
    fn printf(f: *const u8, ...) -> i32;
    fn fflush(to: *mut u8) -> i32;
}

fn main() {
    for i in 0..1000000u32 {
        #[unsafe(ffi)]
        printf("line %u of the file\n\0" as *const u8, i);
        #[unsafe(ffi)]
        fflush(0 as usize as *mut u8);
    }
}
