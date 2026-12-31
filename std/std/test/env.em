use std::{env, file, sys::Error};

#[test]
fn arguments() {
    let all = env::args();

    assert!(all.len() >= 1);

    // WebAssembly only reaches the folders that it is given.
    #[when(os != "wasi")]
    assert!(file::exists(&all[0]));
}

#[test]
fn variables() {
    assert!(env::var("PATH").some() && env::var("LEM_HAS_NO_SUCH").none());

    // No other thread is there.
    #[unsafe(mem)]
    {
        env::set("LEM_TEST", "d\u{e9}j\u{e0} = \u{1f34b}").get();
        same!(&*env::var("LEM_TEST").get(), "d\u{e9}j\u{e0} = \u{1f34b}");
        env::set("LEM_TEST", "").get();
        same!(&*env::var("LEM_TEST").get(), "");
        env::set("LEM_TEST", "2").get();
        same!(env::set("a=b", "c").error(), Some(Error::INVALID));
        same!(env::set("", "c").error(), Some(Error::INVALID));
    }

    let all = env::vars();

    assert!(all.iter().any(|x| *x.0 == *"LEM_TEST" && *x.1 == *"2"));
    assert!(env::home().some());
}
