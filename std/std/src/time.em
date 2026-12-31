// Clocks and dates. All times are nanoseconds, and `MS` and `SEC` say how many a longer one has.
// Dates are in UTC, and the calendar is that of Gregory, also before it began.

use alloc::{fmt, Str};
use core::fmt::Write;
use core::form::digits;

// `now` counts from some moment, to measure how long something takes, `unix` from the first of
// January 1970 in Greenwich, and `sleep` does nothing for so long, or a little longer.
pub use os::time::{now, sleep, unix};

pub const US: u64 = 1000;
pub const MS: u64 = 1000000;
pub const SEC: u64 = 1000000000;

// A length of time, to show: `println!(Span(t.elapsed()))` writes such as `1.25s`, `3ms` or
// `2h05m`. Below a minute it has up to three digits behind the point.
#[derive(Copy, Equal, Order)]
pub struct Span(pub u64);

impl Debug for Span {
    fn debug<W: Write>(&self, to: &mut W) {
        let n = self.0;

        if n >= 3600 * SEC {
            write!(to, n / (3600 * SEC), "h", digits(n / (60 * SEC) % 60, 10, 2), "m");
        } else if n >= 60 * SEC {
            write!(to, n / (60 * SEC), "m", digits(n / SEC % 60, 10, 2), "s");
        } else {
            let (unit, name) = if n >= SEC {
                (SEC, "s")
            } else if n >= MS {
                (MS, "ms")
            } else if n >= US {
                (US, "us")
            } else {
                (1, "ns")
            };
            let mut part = n % unit * 1000 / unit;
            let mut width = 3usize;

            (n / unit).debug(to);

            if part > 0 {
                while part % 10 == 0 {
                    part /= 10;
                    width -= 1;
                }

                write!(to, ".", digits(part, 10, width));
            }

            to.write(name);
        }
    }
}

// Measures how long something takes, by `now`.
#[derive(Clone, Copy)]
pub struct Timer {
    from: u64,
}

impl Timer {
    // Starts now.
    pub fn new() -> Timer {
        Timer { from: now() }
    }

    // The nanoseconds since it started.
    pub fn elapsed(&self) -> u64 {
        now() - self.from
    }

    // The same, and it starts again.
    pub fn lap(&mut self) -> u64 {
        let at = now();

        at - replace(&mut self.from, at)
    }
}

const DAY: u64 = 86400 * SEC;

#[derive(Copy, Equal, Debug)]
pub enum Weekday {
    Monday,
    Tuesday,
    Wednesday,
    Thursday,
    Friday,
    Saturday,
    Sunday,
}

// A moment as a calendar and a clock show it. It prints as ISO 8601 writes it, such as
// `2026-12-31T21:04:14.5Z`, and `parse` reads that.
#[derive(Copy, Equal, Order)]
pub struct Date {
    pub year: u32,
    // From 1 on, as `day` is.
    pub month: u8,
    pub day: u8,
    pub hour: u8,
    pub minute: u8,
    pub second: u8,
    pub nanos: u32,
}

impl Date {
    // The date of so many nanoseconds since 1970, as `unix` counts them.
    pub fn at(unix: u64) -> Date {
        // Years of 400, which all have the same days, and which begin in March, so that the day
        // that only some have is the last one.
        let z = unix / DAY + 719468;
        let (era, doe) = (z / 146097, z % 146097);
        let yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
        let doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
        // Months from March on have 31, 30, 31, 30, 31 days, and again.
        let mp = (5 * doy + 2) / 153;
        let month = if mp < 10 { mp + 3 } else { mp - 9 };
        let secs = unix % DAY / SEC;

        Date {
            year: (yoe + era * 400 + (month <= 2) as u64) as u32,
            month: month as u8,
            day: (doy - (153 * mp + 2) / 5 + 1) as u8,
            hour: (secs / 3600) as u8,
            minute: (secs / 60 % 60) as u8,
            second: (secs % 60) as u8,
            nanos: (unix % SEC) as u32,
        }
    }

    // The date and time of now.
    pub fn now() -> Date {
        Date::at(unix())
    }

    // The same moment `n` days later, or earlier for a negative `n`, or `None` for a date before 1970
    // or too late for 64 bits.
    pub fn add_days(&self, n: i64) -> Option<Date> {
        let at = self.unix()?;
        let (step, far) = __mul_over(n.abs() as u64, DAY);
        let (at, over) = if n < 0 { __sub_over(at, step) } else { __add_over(at, step) };

        if far || over { None } else { Some(Date::at(at)) }
    }

    // The day of the year, from 1 on.
    pub fn day_of_year(&self) -> u32 {
        let first = Date { month: 1, day: 1, ..*self };

        (self.days() - first.days()) as u32 + 1
    }

    // The text of the date by a pattern: `%Y` `%m` `%d` `%H` `%M` `%S` are the year, month, day,
    // hour, minute and second with leading zeros, `%j` the day of the year, `%a` the first three
    // letters of the weekday, and `%%` a `%`. Other signs stay as they are.
    pub fn format(&self, pattern: &str) -> Str {
        let mut all = Str::with(pattern.len() + 16);
        let mut rest: &str = pattern;

        while let Some((plain, code)) = rest.cut("%") {
            all += plain;

            let c = if code.empty() { 0u8 } else { code.bytes()[0] };

            rest = match c {
                'Y' | 'm' | 'd' | 'H' | 'M' | 'S' | 'j' | 'a' | '%' => code.sub(1, code.len()),
                _ => code,
            };

            match c {
                'Y' => write!(&mut all, digits(self.year, 10, 4)),
                'm' => write!(&mut all, digits(self.month, 10, 2)),
                'd' => write!(&mut all, digits(self.day, 10, 2)),
                'H' => write!(&mut all, digits(self.hour, 10, 2)),
                'M' => write!(&mut all, digits(self.minute, 10, 2)),
                'S' => write!(&mut all, digits(self.second, 10, 2)),
                'j' => write!(&mut all, digits(self.day_of_year(), 10, 3)),
                'a' => all += &*fmt!(self.weekday()).sub(0, 3),
                _ => all += "%",
            }
        }

        all += rest;
        all
    }

    // The nanoseconds since 1970, or `None` if there is no such date, or if it is before 1970 or
    // too late for 64 bits, which is in the year 2554.
    pub fn unix(&self) -> Option<u64> {
        if !self.valid() || self.days() < 0 {
            return None;
        }

        let secs = self.hour as u64 * 3600 + self.minute as u64 * 60 + self.second as u64;
        let (all, over) = __mul_over(self.days() as u64, DAY);
        let (all, far) = __add_over(all, secs * SEC + self.nanos as u64);

        if over || far { None } else { Some(all) }
    }

    pub fn weekday(&self) -> Weekday {
        let days = [
            Weekday::Monday,
            Weekday::Tuesday,
            Weekday::Wednesday,
            Weekday::Thursday,
            Weekday::Friday,
            Weekday::Saturday,
            Weekday::Sunday,
        ];

        // The first day of 1970 was a Thursday.
        days[((self.days() % 7 + 10) % 7) as usize]
    }

    // Whether the month and the day exist, and the time is one of a day.
    pub fn valid(&self) -> bool {
        let leap = self.year % 4 == 0 && (self.year % 100 != 0 || self.year % 400 == 0);
        let days = match self.month {
            2 => 28 + leap as u8,
            4 | 6 | 9 | 11 => 30,
            _ => 31,
        };

        self.month >= 1
            && self.month <= 12
            && self.day >= 1
            && self.day <= days
            && self.hour < 24
            && self.minute < 60
            && self.second < 60
            && self.nanos < 1000000000
    }

    // The days since the first of January 1970.
    fn days(&self) -> i64 {
        let month = self.month as i64;
        let year = self.year as i64 - (month <= 2) as i64;
        let era = if year < 0 { -1 } else { year / 400 };
        let yoe = year - era * 400;
        let doy = (153 * ((month + 9) % 12) + 2) / 5 + self.day as i64 - 1;

        era * 146097 + yoe * 365 + yoe / 4 - yoe / 100 + doy - 719468
    }
}

// The last `len` digits of `n`, at `to[at..]`.
fn figures(to: &mut [u8], at: usize, len: usize, n: u32) {
    let mut left = n;

    for i in 0..len {
        to[at + len - 1 - i] = '0' + (left % 10) as u8;
        left /= 10;
    }
}

// The number that these digits are, if all of them are digits.
fn number(all: &[u8]) -> Option<u32> {
    let mut n = 0u32;

    for c in all {
        n = n * 10 + c.val(10)?;
    }

    Some(n)
}

impl Debug for Date {
    fn debug<W: Write>(&self, to: &mut W) {
        // A date by hand can have a year of more than 4 digits.
        if self.year > 9999 {
            (self.year / 10000).debug(to);
        }

        let mut text = [0u8; 30];
        let mut end = 19;

        figures(&mut text, 0, 4, self.year % 10000);
        figures(&mut text, 5, 2, self.month as u32);
        figures(&mut text, 8, 2, self.day as u32);
        figures(&mut text, 11, 2, self.hour as u32);
        figures(&mut text, 14, 2, self.minute as u32);
        figures(&mut text, 17, 2, self.second as u32);
        text[4] = '-';
        text[7] = '-';
        text[10] = 'T';
        text[13] = ':';
        text[16] = ':';

        // The fraction of a second, without the zeros at its end.
        if self.nanos > 0 {
            text[19] = '.';
            figures(&mut text, 20, 9, self.nanos);
            end = 29;

            while text[end - 1] == '0' {
                end -= 1;
            }
        }

        text[end] = 'Z';

        #[unsafe(mem)]
        to.write(__text(&text[..end + 1]));
    }
}

// Reads what `Debug` writes: a date and a time with `T` between them, up to 9 digits behind the
// point of the seconds, and `Z` for UTC.
impl Parse for Date {
    fn parse(text: &str) -> Option<Date> {
        let all = text.bytes();
        let len = all.len();

        if len < 20 || len > 30 || all[len - 1] != 'Z' || all[4] != '-' || all[7] != '-' {
            return None;
        }

        if all[10] != 'T' || all[13] != ':' || all[16] != ':' {
            return None;
        }

        let mut nanos = 0;

        if len > 20 {
            if all[19] != '.' || len == 21 {
                return None;
            }

            nanos = number(&all[20..len - 1])?;

            for _ in len - 1..29 {
                nanos *= 10;
            }
        }

        let date = Date {
            year: number(&all[..4])?,
            month: number(&all[5..7])? as u8,
            day: number(&all[8..10])? as u8,
            hour: number(&all[11..13])? as u8,
            minute: number(&all[14..16])? as u8,
            second: number(&all[17..19])? as u8,
            nanos,
        };

        if date.valid() { Some(date) } else { None }
    }
}
