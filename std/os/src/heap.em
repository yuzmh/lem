// The memory of the library for C, which the usual allocator of `alloc` uses. This needs only
// `core`.

#![when(libc)]

extern "C" {
    pub fn malloc(size: usize) -> *mut u8;
    pub fn realloc(at: *mut u8, size: usize) -> *mut u8;
    pub fn free(at: *mut u8);
}
