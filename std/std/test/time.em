use std::time::{self, Date, Weekday, MS, SEC};

fn text(date: &Date) -> alloc::Str {
    alloc::fmt!(date)
}

#[test]
fn clocks() {
    let (start, wall) = (time::now(), time::unix());

    time::sleep(5 * MS);
    assert!(time::now() - start >= 5 * MS && time::unix() > wall);

    // Between 2025 and 2100.
    assert!(wall > 1735689600 * SEC && wall < 4102444800 * SEC);
    time::sleep(0);
}

#[test]
fn known_dates() {
    same!(&*text(&Date::at(0)), "1970-01-01T00:00:00Z");
    same!(&*text(&Date::at(1798751054 * SEC)), "2026-12-31T21:04:14Z");
    same!(&*text(&Date::at(951827696 * SEC)), "2000-02-29T12:34:56Z");
    same!(&*text(&Date::at(4107542400 * SEC - 1)), "2100-02-28T23:59:59.999999999Z");
    same!(&*text(&Date::at(4107542400 * SEC)), "2100-03-01T00:00:00Z");
    same!(&*text(&Date::at(SEC / 2)), "1970-01-01T00:00:00.5Z");
    same!(&*text(&Date::at(1000)), "1970-01-01T00:00:00.000001Z");
    same!(&*text(&Date::at(u64::MAX)), "2554-07-21T23:34:33.709551615Z");
}

#[test]
fn there_and_back() {
    let mut rand = std::rand::Rand::from(1);

    for _ in 0..10000 {
        let at = rand.next();
        let date = Date::at(at);

        same!(date.unix(), Some(at));
        same!(text(&date).parse::<Date>(), Some(date));
    }

    // Each day of some hundred years follows the one before.
    let mut before = Date::at(0);

    for day in 1..200000u64 {
        let date = Date::at(day * 86400 * SEC);

        assert!(date > before && date.valid());
        assert!(date.day == 1 || date.day == before.day + 1);
        before = date;
    }
}

#[test]
fn days_of_the_week() {
    assert!(Date::at(0).weekday() == Weekday::Thursday);
    assert!("2026-12-31T00:00:00Z".parse::<Date>().get().weekday() == Weekday::Thursday);
    assert!("2027-01-04T00:00:00Z".parse::<Date>().get().weekday() == Weekday::Monday);
    assert!("1969-12-31T00:00:00Z".parse::<Date>().get().weekday() == Weekday::Wednesday);
    assert!("0000-01-01T00:00:00Z".parse::<Date>().get().weekday() == Weekday::Saturday);
}

#[test]
fn reading_dates() {
    let date = "2026-12-31T21:04:14.0125Z".parse::<Date>().get();

    same!(date.nanos, 12500000);
    same!(date.unix(), Some(1798751054 * SEC + 12500000));
    same!("1969-12-31T23:59:59Z".parse::<Date>().get().unix(), None);
    same!("9999-12-31T23:59:59Z".parse::<Date>().get().unix(), None);
    assert!("2024-02-29T00:00:00Z".parse::<Date>().some());

    for wrong in &[
        "",
        "2026-12-31",
        "2026-12-31T21:04:14",
        "2026-12-31 21:04:14Z",
        "2026-12-31T21:04:14+01:00",
        "2026-12-31T21:04:14.Z",
        "2026-12-31T21:04:14,5Z",
        "2026-12-31T21:04:14.1234567890Z",
        "2026-13-01T00:00:00Z",
        "2026-02-29T00:00:00Z",
        "2100-02-29T00:00:00Z",
        "2026-04-31T00:00:00Z",
        "2026-00-10T00:00:00Z",
        "2026-01-01T24:00:00Z",
        "2026-01-01T00:60:00Z",
        "2026-01-01T00:00:60Z",
        "+026-01-01T00:00:00Z",
        "2026-0a-01T00:00:00Z",
    ] {
        assert!(wrong.parse::<Date>().none());
    }
}
