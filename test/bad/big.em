// A function that needs itself with ever larger types.

fn larger<T>(x: &T) { //! ever larger types
    larger(&(x, x));
}

fn start() {
    larger(&1u8);
}

fn longer<T>(x: &T) { //! ever larger types
    longer(&x);
}

fn deeper<T>(x: T) { //! ever larger types
    deeper((x, 1));
}

fn starttwo() {
    longer(&1u8);
    deeper(1u8);
}
