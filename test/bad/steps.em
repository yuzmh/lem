// A computation that never ends.

const LOOP: u32 = forever();
const fn forever() -> u32 { let mut x = 0u32; loop { x = x +% 1; } } //! too many steps
