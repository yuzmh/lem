// A function that needs itself with ever larger types.

fn larger<T>(x: &T) { larger(&(x, x)); } //! ever larger types
fn start() { larger(&1u8); }
