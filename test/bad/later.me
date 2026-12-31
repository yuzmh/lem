use alloc::vec::Vec;

fn unknown() {
    let v = Vec::new(); //! nothing tells what `T` is; write it as `new::<...>`
}

fn length() {
    let v = Vec::new(); //! nothing tells what `T` is

    v.len();
}

fn other() {
    let mut v = Vec::new();

    v.push(1u32);
    v.push(2u8); //! expected `u32`, but this is `u8`
}

fn enums() {
    let mut o = None;

    o = Some(1u8);
    o = Some(2u32); //! expected `u8`, but this is `u32`
}

fn matches() {
    let o = None; //! nothing tells what `T` is; write it as `Option::<...>`

    match o {
        Some(x) => {}
        None => {}
    }
}

fn wrong() {
    let v = Vec::new(); //! nothing tells what `T` is
    let x: u32 = v;
}

fn moved() -> Vec<u8> {
    let v = Vec::new();
    let w = v;
    let z = v; //! `v` has no value here

    w
}

fn fixed() {
    let v = Vec::new();

    v.push(1u8); //! `v` is not `mut`
}

// A mistake that has nothing to do with it is told once.
fn beside() {
    let mut v = Vec::new();
    let x: u8 = true; //! expected `u8`, but this is `bool`

    v.push(1u8);
}

fn closure() {
    let f = |x| x; //! nothing tells the types of the parameters of this closure
}

// A type that would be a part of itself is never found.
fn itself(n: u32) {
    let add = |x| x = |x| x + n; //! this cannot change, because `x` is not `mut`
}
