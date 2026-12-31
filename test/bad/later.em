use alloc::vec::Vec;

fn unknown() {
    let v = Vec::new(); //! nothing tells what `T` is; write it as `new::<...>`
}

fn length() {
    let v = Vec::new();

    v.len(); //! nothing tells yet what `alloc::vec::Vec<_>` is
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

fn loops() {
    let v = Vec::new();

    for x in &v {} //! nothing tells yet what `alloc::vec::Vec<_>` is
}

fn matches() {
    let o = None;

    match o { //! nothing tells yet what `core::option::Option<_>` is
        Some(x) => {}
        None => {}
    }
}

fn wrong() {
    let v = Vec::new();
    let x: u32 = v; //! expected `u32`, but this is `alloc::vec::Vec<_>`
}

fn closures() {
    let v = Vec::new();
    let f = || v.len(); //! nothing tells yet what `alloc::vec::Vec<_>` is

    f();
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
