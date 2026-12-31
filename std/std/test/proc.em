// Each test here also runs itself again as the other program, so it needs none of the system.

#![when(os != "wasi")]

use alloc::{fmt, Str, Vec};
use std::{dir, env, file, file::File, path, proc, proc::Command, Error, time};

// Acts as the other program, if the environment says so.
fn helper() {
    let Some(role) = env::var("LEM_ROLE") else { return };

    if &*role == "args" {
        for word in &env::args()[3..] {
            println!("<", &**word, ">");
        }
    } else if &*role == "cat" {
        let mut input = File::input();

        while let Some(line) = input.line().get() {
            println!(line);
        }
    } else if &*role == "large" {
        // Much output before the input is read.
        for i in 0..20000u32 {
            println!("0123456789012345678901234567890123456789");
        }

        proc::exit(File::input().rest().get().len() as i32 % 100);
    } else if &*role == "env" {
        println!(&*env::var("LEM_A").or_default(), ",", &*env::var("LEM_B").or_default());
        println!(env::var("PATH").some());
    } else if &*role == "dir" {
        println!(&*path::name(&dir::here().get()));
    } else if &*role == "sleep" {
        time::sleep(20 * time::SEC);
    } else if &*role == "write" {
        time::sleep(100 * time::MS);
        file::write(&env::var("LEM_A").get(), "done".bytes()).get();
    } else {
        proc::exit(3);
    }

    proc::exit(0);
}

fn me(role: &str) -> Command {
    let args = env::args();
    // From the root, since a test runs it in another folder.
    let program = path::full(&args[0]).get();

    Command::new(&program).arg(&args[1]).arg("1").env("LEM_ROLE", role)
}

// The output without the `\r` of Windows.
fn said(command: &Command) -> Str {
    let x = command.output().get();
    let mut out = Str::new();

    same!(x.code, 0);

    for c in Str::lossy(&x.bytes).chars() {
        if c != '\r' {
            out.push(c);
        }
    }

    out
}

#[test]
fn arguments() {
    helper();

    let words = [
        "a b",
        "",
        "$HOME",
        "\"quoted\"",
        "back\\slash",
        "ends\\",
        "a \\\" b\\",
        "d\u{e9}j\u{e0} \u{1f34b}",
        "a&b|c>d",
    ];
    let mut command = me("args");
    let mut want = Str::new();

    for word in &words {
        command = command.arg(*word);
        want += &fmt!("<", *word, ">\n");
    }

    same!(said(&command), want);
}

#[test]
fn codes() {
    helper();

    same!(me("fail").run().get(), 3);
    same!(Command::new("lem-has-no-such").run().error(), Some(Error::MISSING));
    same!(Command::new("lem-has-no-such").output().error(), Some(Error::MISSING));
    same!(me("cat").arg("a\0b").run().error(), Some(Error::INVALID));
}

#[test]
fn input() {
    helper();

    same!(&*said(&me("cat").input("one\ntwo\n".bytes())), "one\ntwo\n");
    same!(&*said(&me("cat").input("".bytes())), "");

    // More than a pipe holds in both ways.
    let all = Vec::repeat('x' as u8, 300042);
    let x = me("large").input(&all).output().get();

    same!(x.code, 42);
    assert!(x.bytes.len() >= 20000 * 41);
}

#[test]
fn environment() {
    helper();

    let command = me("env").env("LEM_A", "1").env("LEM_B", "d\u{e9}").env("LEM_A", "2");

    same!(&*said(&command), "2,d\u{e9}\ntrue\n");
    same!(me("env").env("a=b", "").run().error(), Some(Error::INVALID));
}

#[test]
fn folder() {
    helper();

    let here = dir::temp().get();
    let name = fmt!(path::name(&here), "\n");

    same!(said(&me("dir").dir(&here)), name);
    assert!(me("dir").dir(&path::join(&here, "none")).run().err());
}

#[test]
fn children() {
    helper();

    let start = time::now();
    let mut child = me("sleep").start().get();

    assert!(child.id() != 0);
    child.kill().get();
    assert!(child.wait().get() != 0);
    assert!(time::now() - start < 15 * time::SEC);

    // One that is dropped goes on.
    let here = dir::temp().get();
    let mark = path::join(&here, "mark");

    me("write").env("LEM_A", &mark).start().get();

    while !file::exists(&mark) || file::info(&mark).get().size < 4 {
        assert!(time::now() - start < 15 * time::SEC);
        time::sleep(10 * time::MS);
    }
}

#[when(unix)]
#[test]
fn programs_side_by_side() {
    let all = [
        Command::new("sort").input("b\nc\na\n".bytes()),
        Command::new("head").arg("-n").arg("2"),
        Command::new("tr").arg("a-z").arg("A-Z"),
    ];
    let said = proc::pipeline(&all).get();

    same!(said.code, 0);
    same!(&*Str::lossy(&said.bytes), "A\nB\n");
    assert!(proc::id() > 0);
}
