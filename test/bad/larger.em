// A function that needs itself with ever larger types.

fn larger<T>(x: &T) { //! ever larger types
    larger(&(x, x));
}

fn start() {
    larger(&1u8);
}
