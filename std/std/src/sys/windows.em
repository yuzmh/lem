// Windows, by its library for C, and by its own functions where that has none.

// Errors.

extern "C" {
    #[name("_errno")]
    pub fn place() -> *const i32;
}

// Time.

extern "C" {
    fn QueryPerformanceCounter(to: *mut i64) -> i32;
    fn QueryPerformanceFrequency(to: *mut i64) -> i32;
    fn GetSystemTimePreciseAsFileTime(to: *mut u64);
    fn Sleep(millis: u32);
}

pub fn now() -> u64 {
    let (mut ticks, mut each) = (0i64, 1i64);

    #[unsafe(ffi)]
    {
        QueryPerformanceCounter(&mut ticks as *mut i64);
        QueryPerformanceFrequency(&mut each as *mut i64);
    }

    (ticks as u128 * 1000000000 / each.max(1) as u128) as u64
}

pub fn unix() -> u64 {
    let mut t = 0u64;

    #[unsafe(ffi)]
    GetSystemTimePreciseAsFileTime(&mut t as *mut u64);

    // It counts parts of 100 nanoseconds since the year 1601.
    (t -% 116444736000000000) *% 100
}

pub fn sleep(nanos: u64) {
    let mut left = nanos.div_up(1000000);

    while left > 0 {
        let part = left.min(1000000000);

        #[unsafe(ffi)]
        Sleep(part as u32);
        left -= part;
    }
}
