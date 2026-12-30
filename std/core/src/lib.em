// The cask `core`: what each program has without a `use`.
//
// The compiler knows none of these names. Attributes tell it what they are for:
// `#[op("+")]` stands before the trait that `a + b` calls. So another cask can
// take the place of this one: write `core = ../mine` under `[depend]`.

pub use option::Option;
pub use option::Result;
pub use mem::swap;
pub use mem::size_of;
pub use mem::align_of;
pub use mem::slice_of;
pub use mem::slice_mut;
pub use mem::zero;
pub use mem::bits;
pub use mem::tag;
pub use mem::Drop;
pub use clone::Copy;
pub use clone::Clone;
pub use clone::Default;
pub use order::Ordering;
pub use order::Equal;
pub use order::Order;
pub use hash::Hash;
pub use hash::mix;
pub use op::Add;
pub use op::Sub;
pub use op::Mul;
pub use op::Div;
pub use op::Rem;
pub use op::And;
pub use op::Or;
pub use op::Xor;
pub use op::Shl;
pub use op::Shr;
pub use op::Neg;
pub use op::Not;
pub use op::Index;
pub use op::IndexMut;
pub use op::Iter;
pub use show::Write;
pub use show::Debug;
pub use output::Output;
pub use output::print;
pub use output::println;
pub use output::eprint;
pub use output::eprintln;
