// The functions of all that gives values.

fn below(n: u32) -> impl Iter<u32> {
    for i in 0..n {
        yield i;
    }
}

fn unknown() {
    below(3).nothing(); //! has no function `nothing`
}

fn moved() {
    let all = below(3);
    let n = all.count();

    all.count(); //! `all` has no value here
}

fn fixed() {
    let all = below(3);

    for x in &mut all {} //! `all` is not `mut`
}

fn shared() {
    let all = below(3);

    for x in &all {} //! cannot be the values of a loop
}

fn wrong() {
    below(3).filter(|x| 3u8).count(); //! expected `bool`
}
