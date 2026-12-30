// A syntax error ends the file.

fn f() {
    let a = [1, 2];
    let s = &a[..=2]; //! expected a value before `..=`
}
