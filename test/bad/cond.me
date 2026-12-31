// A condition reads its value, like all else.


fn changed() {
    let mut b = true;
    let r = &b;

    b = false; //! `b` cannot change, because it is borrowed

    if *r {
        println!("yes");
    }
}

fn borrowed() {
    let mut b = true;
    let r = &mut b;

    if b { //! `b` cannot be read, because it is borrowed with &mut
        *r = false;
    }
}

fn looped() {
    let mut b = true;
    let r = &b;
    let mut n = 0u32;

    while *r {
        n += 1;
        b = n < 3; //! `b` cannot change, because it is borrowed
    }
}

struct Owner { is: bool }

impl Owner {
    fn drop(&mut self) {}
}

fn take(o: Owner) {}

fn moved() {
    let o = Owner { is: true };

    take(o);

    if o.is { //! `o` has no value here
        println!("yes");
    }
}

fn matched() {
    let o = Owner { is: true };

    take(o);

    match o.is {
        true => println!("yes"), //! `o` has no value here
        false => {},
    }
}
