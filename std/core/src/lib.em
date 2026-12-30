// The cask `core`: what each program has without a `use`.
//
// The compiler knows none of these names. Attributes tell it what they are for, so another cask
// can take the place of this one: write `core = ../mine` under `[depend]`.

pub use check::{matches, todo};
pub use clone::{Clone, Copy, Default};
pub use fmt::{write, writeln, Debug, Write};
pub use hash::{mix, Hash};
pub use mem::{align_of, bits, replace, size_of, slice_mut, slice_of, swap, tag, text_of, zero, Drop};
pub use op::{Add, AddAssign, And, AndAssign, Deref, DerefMut, Div, DivAssign, Index, IndexMut, Iter, Mul, MulAssign, Neg, Not, Or, OrAssign, Rem, RemAssign, Shl, ShlAssign, Shr, ShrAssign, Sub, SubAssign, Xor, XorAssign};
pub use option::Option;
pub use order::{Equal, Order, Ordering};
pub use parse::Parse;
pub use result::Result;

#[when(os != "none")]
pub use check::{dbg, differ, same};

#[when(os != "none")]
pub use output::{eprint, eprintln, print, println, Output};
