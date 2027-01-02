# Time

Measure how long something takes, wait, and work with dates in UTC. They are in `std::time`.

```rust
use std::time::{self, Span, Timer};

fn main() {
    let timer = Timer::new();

    time::sleep(10 * time::MS);
    println!("took {}", Span(timer.elapsed()));
}
```

It prints something like `took 10.08ms`.

## Clocks

Times are nanoseconds in a `u64`. `US`, `MS` and `SEC` say how many a longer one has.

| Function   | What it gives                                        |
| ---------- | ---------------------------------------------------- |
| `now()`    | a clock that nobody sets, to measure with            |
| `unix()`   | the nanoseconds since 1970 in Greenwich              |
| `sleep(n)` | does nothing for `n` nanoseconds, or a little longer |

Use `now` to measure: the clock of `unix` can jump when the system sets it.

## Timer and Span

| Function       | What it gives                    |
| -------------- | -------------------------------- |
| `Timer::new()` | a timer that starts now          |
| `elapsed()`    | the nanoseconds since it started |
| `lap()`        | the same, and it starts again    |
| `Span(nanos)`  | a length of time, to print       |

A `Span` prints as `0ns`, `999ns`, `1.5us`, `3ms`, `1.25s`, `1m01s` or `1h05m`.

```rust
use alloc::fmt;
use std::time::{Span, SEC};

#[test]
fn spans() {
    same!(fmt!("{}", Span(1_500)), "1.5us");
    same!(fmt!("{}", Span(3_900 * SEC)), "1h05m");
}
```

## Dates

A `Date` is a moment as a calendar and a clock show it, in UTC. Its fields are `year`, `month`,
`day`, `hour`, `minute`, `second` and `nanos`.

| Function          | What it gives                                      |
| ----------------- | -------------------------------------------------- |
| `Date::now()`     | the date and time of now                           |
| `Date::at(nanos)` | the date so long after 1970                        |
| `unix()`          | back to nanoseconds, or `None` if out of range     |
| `valid()`         | whether such a date exists                         |
| `weekday()`       | a `Weekday`                                        |
| `day_of_year()`   | from 1 on                                          |
| `add_days(n)`     | the same time `n` days later or earlier, or `None` |
| `format(pattern)` | a `Str` by a pattern                               |

It prints as ISO 8601 writes it, and `parse` reads that:

```rust
use std::time::{Date, Weekday, SEC};

fn main() {
    let date = Date::at(1798751054 * SEC);

    println!("{date}");
    println!("{}", date.add_days(1).get());
    println!("{}", date.format("%a %d/%m/%Y, day %j"));
    assert!("2026-12-31T21:04:14Z".parse::<Date>() == Some(date));
    assert!(date.weekday() == Weekday::Thursday);
}
```

```text
2026-12-31T21:04:14Z
2027-01-01T21:04:14Z
Thu 31/12/2026, day 365
```

The pattern knows `%Y %m %d %H %M %S` (with leading zeros), `%j` the day of the year, `%a` the
first three letters of the weekday and `%%`. Other signs stay.

`parse` accepts `Z` or a numeric offset such as `+05:30` and up to 9 digits of a second.
It converts the time to UTC. For display, `date.shifted(330)` moves the clock ahead by 330
minutes. Use an offset strictly between -1440 and 1440 minutes.

`unix()` and `add_days`
give `None` for a date that does not exist, for one before 1970 and for one after the year 2554,
which 64 bits cannot count.

## What there is not

There is no database of named time zones and no support for leap seconds.

Next: [Random numbers](rand.md).
