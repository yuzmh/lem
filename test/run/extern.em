// Variables of C, which Windows has other ones of.

#![when(unix)]

extern "C" {
    static environ: *const *const u8;

    #[name("optind")]
    static mut_index: i32;

    fn setenv(name: *const u8, value: *const u8, over: i32) -> i32;
}

#[test]
fn reads() {
    let all = #[unsafe(ffi)]
    environ;

    assert!(all as usize != 0);
}

// What C changes is read again.
#[test]
fn changes() {
    let at = #[unsafe(ffi)]
    environ;

    for i in 0..64u8 {
        let name = ['A' + i % 26, 'a' + i % 26, 'x', 0];

        #[unsafe(ffi)]
        setenv(&name as *const u8, "1\0" as *const u8, 1);
    }

    let now = #[unsafe(ffi)]
    environ;

    assert!(at as usize != now as usize);
}

#[test]
fn writes() {
    #[unsafe(ffi)]
    {
        mut_index = 5;
        assert!(mut_index == 5);
        mut_index = 1;
        assert!(mut_index == 1);
    }
}
