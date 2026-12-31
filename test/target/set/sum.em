#[expose]
pub fn mixed(at: &[u32]) -> u32 {
    let mut mix = 0u32;

    for x in at {
        mix ^= *x;
    }

    mix
}
