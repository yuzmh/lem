// There are no other programs, only the end of this one.

#![when(os == "wasi")]

extern "C" {
    #[name("exit")]
    fn leave(code: i32) -> never;
}

// Ends the program that runs this.
pub fn exit(code: i32) -> never {
    #[unsafe(ffi)]
    leave(code)
}
