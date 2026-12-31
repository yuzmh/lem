# Time and dates

On this page: clocks, waiting, and dates in UTC. They are in `std::time`.

## Clocks

Times are nanoseconds in a `u64`. `time::SEC`, `time::MS` and `time::US` are how many a second, and
so on, has.

```rust
use std::time;

#[test]
fn measured() {
    let start = time::now();

    time::sleep(2 * time::MS);
    assert!(time::now() - start >= 2 * time::MS);
}
```

`now()` is a clock that nobody sets, to measure with. `unix()` is the time since 1970.

## Dates

A `Date` is a moment as a calendar and a clock show it, in UTC. `Date::at(nanos)` makes one from the
time since 1970, and `unix()` goes back. It prints as ISO 8601 writes it, and `parse` reads that:

```rust
use std::time::{Date, Weekday, SEC};

#[test]
fn dates() {
    let date = Date::at(1798751054 * SEC);

    same!(&*alloc::fmt!(date), "2026-12-31T21:04:14Z");
    same!("2026-12-31T21:04:14Z".parse::<Date>(), Some(date));
    assert!(date.year == 2026 && date.weekday() == Weekday::Thursday);
}
```

The fields are `year`, `month`, `day`, `hour`, `minute`, `second` and `nanos`. The fraction of a
second prints without the zeros at its end, such as `21:04:14.5Z`, and `parse` takes up to 9 digits.
It takes only UTC, with `T` and `Z`.

`unix()` is `None` for a date that does not exist, such as the 30th of February, for one before
1970, and for one after the year 2554, which 64 bits cannot count. `valid()` tells whether the date
exists.

There are no time zones, and no leap seconds.

Next: [Random numbers](rand.md).
