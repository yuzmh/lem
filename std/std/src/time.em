// Clocks. All times are nanoseconds, and `MS` and `SEC` say how many a longer one has.

use sys::host;

pub const US: u64 = 1000;
pub const MS: u64 = 1000000;
pub const SEC: u64 = 1000000000;

// The nanoseconds since some moment, to measure how long something takes.
pub fn now() -> u64 {
    host::now()
}

// The nanoseconds since the first of January 1970, in Greenwich.
pub fn unix() -> u64 {
    host::unix()
}

// Does nothing for so many nanoseconds, or a little longer.
pub fn sleep(nanos: u64) {
    host::sleep(nanos)
}
