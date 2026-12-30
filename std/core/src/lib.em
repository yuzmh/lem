// The cask `core`: what each program has without a `use`.
//
// The compiler knows none of these names. Attributes tell it what they are for:
// `#[op("+")]` stands before the trait that `a + b` calls. So another cask can
// take the place of this one: write `core = ../mine` under `[depend]`.

pub use option::{Option, Result};
pub use mem::{swap, size_of, align_of, slice_of, slice_mut, zero, bits, tag, Drop};
pub use clone::{Copy, Clone, Default};
pub use order::{Ordering, Equal, Order};
pub use hash::{Hash, mix};
pub use op::{Add, Sub, Mul, Div, Rem, And, Or, Xor, Shl, Shr, Neg, Not, Index, IndexMut, Iter};
pub use show::{Write, Debug};
pub use output::{Output, print, println, eprint, eprintln};
