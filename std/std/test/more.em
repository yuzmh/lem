use alloc::{fmt, Str, Vec};
use std::{
    dir, file, file::File, io, io::{Buffered, Stream}, path, rand::Rand, sync::{Barrier, Channel, RwLock}, thread, time,
    time::{Date, Span, Timer},
};

#[test]
fn lines_and_appending() {
    let here = dir::temp().get();
    let path = path::join(&here, "a.txt");

    file::append(&path, "one\n".bytes()).get();
    file::append(&path, "two\n".bytes()).get();

    let mut all = Vec::new();

    for line in file::lines(&path) {
        all.push(line.get());
    }

    same!(all.len(), 2);
    same!(&*all[1], "two");
    assert!(file::lines(&path::join(&here, "none")).next().get().error() == Some(Error::MISSING));
}

#[test]
fn reading_and_writing_in_turn() {
    let here = dir::temp().get();
    let path = path::join(&here, "a.txt");

    file::write(&path, "one\ntwo\nthree\n".bytes()).get();

    {
        let mut f = File::open(&path).get();
        let copy = path::join(&here, "b.txt");
        let mut to = File::create(&copy).get();

        same!(io::copy(&mut *f, &mut *to).get(), 14);
        same!(&*file::text(&copy).get(), "one\ntwo\nthree\n");
    }
}

#[when(unix)]
extern "C" {
    fn geteuid() -> u32;
}

// Whether this runs as the root of a Unix, who can write to all files.
fn root() -> bool {
    #[when(unix)]
    return #[unsafe(ffi)] geteuid() == 0;

    #[when(!unix)]
    false
}

#[test]
fn second_names() {
    let here = dir::temp().get();
    let a = path::join(&here, "a");
    let b = path::join(&here, "b");

    file::write(&a, "x".bytes()).get();
    file::link(&a, &b).get();
    file::write(&a, "xy".bytes()).get();
    same!(&*file::text(&b).get(), "xy");

    file::set_readonly(&a, true).get();
    same!(file::info(&a).get().writable, root());
    file::set_readonly(&a, false).get();
    assert!(file::info(&a).get().writable);
}

#[when(unix)]
#[test]
fn symbolic_links() {
    let here = dir::temp().get();
    let a = path::join(&here, "a");

    file::write(&a, "x".bytes()).get();
    file::symlink("a", &path::join(&here, "b")).get();
    same!(&*file::text(&path::join(&here, "b")).get(), "x");
    assert!(file::info(&path::join(&here, "b")).get().kind == file::Kind::Link);
}

#[test]
fn parts_of_paths() {
    assert!(*Vec::from(path::parts("/a//b/c/")) == ["a", "b", "c"]);
    same!(&*path::with_ext("a/b.tar.gz", "zip"), "a/b.tar.zip");
    same!(&*path::with_ext("a/b", "c"), "a/b.c");
    same!(&*path::with_ext("a/b.c", ""), "a/b");
    same!(&*path::with_ext("/", "c"), "/");
}

#[test]
fn lengths_of_time() {
    for (nanos, want) in &[
        (0u64, "0ns"), (999, "999ns"), (1500, "1.5us"), (3000000, "3ms"), (1250000000, "1.25s"),
        (61 * time::SEC, "1m01s"), (3600 * time::SEC + 5 * 60 * time::SEC, "1h05m"),
    ] {
        same!(&*fmt!(Span(*nanos)), *want);
    }

    let mut t = Timer::new();

    time::sleep(time::MS);
    assert!(t.lap() >= time::MS && t.elapsed() < time::SEC);
}

#[test]
fn days() {
    let date = "2026-12-31T21:04:05Z".parse::<Date>().get();

    same!(&*fmt!(date.add_days(1).get()), "2027-01-01T21:04:05Z");
    same!(date.add_days(-365).get().year, 2025);
    same!(date.day_of_year(), 365);
    same!(&*date.format("%a %d/%m/%Y %H:%M:%S %j 100%% %q %"), "Thu 31/12/2026 21:04:05 365 100% %q %");
    assert!(date.add_days(-30000).none());
}

#[test]
fn chances() {
    let mut r = Rand::from(1);
    let mut sum = 0.0;
    let mut counts = [0usize; 3];

    for _ in 0..3000 {
        sum += r.normal(5.0, 1.0);
        counts[r.weighted(&[1.0, 0.0, 3.0]).get()] += 1;
        assert!(!r.chance(0.0) && r.chance(1.0));
    }

    assert!((sum / 3000.0 - 5.0).abs() < 0.2);
    assert!(counts[1] == 0 && counts[2] > 2 * counts[0]);
    assert!(r.weighted(&[0.0]).none() && r.weighted(&[]).none());
}

#[test]
fn many_read_one_writes() {
    let all = RwLock::new(Vec::new());

    thread::each(4, |i| {
        for k in 0..200 {
            if k % 10 == 0 {
                all.write().push(i);
            } else {
                let n = all.read().len();

                assert!(n <= 80);
            }
        }
    });

    same!(all.read().len(), 80);
}

#[test]
fn meetings() {
    let meet = Barrier::new(4);
    let before = Atomic::new(0u32);
    let last = Atomic::new(0u32);

    thread::each(4, |_| {
        for _ in 0..50 {
            before.add(1, SeqCst);

            if meet.wait() {
                last.add(1, SeqCst);
            }

            assert!(before.load(SeqCst) % 4 == 0 || before.load(SeqCst) > 4);
        }
    });

    same!(last.load(SeqCst), 50);
}

#[test]
fn a_channel_with_a_limit() {
    let numbers = Channel::bounded(2);
    let (_, sum) = thread::both(
        || {
            for n in 0..1000u32 {
                assert!(numbers.send(n));
            }

            numbers.close();
        },
        || {
            let mut sum = 0;

            while let Some(n) = numbers.recv() {
                sum += n;
            }

            sum
        },
    );

    same!(sum, 499500);
    assert!(numbers.try_recv().none() && !numbers.send(1));
}
