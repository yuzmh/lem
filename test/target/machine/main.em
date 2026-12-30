#[when(has(sse4_2))]
#[export]
fn which() -> u32 {
    42
}

#[when(!has(sse4_2))]
#[export]
fn which() -> u32 {
    24
}

#[export]
fn thrice(x: f64) -> f64 {
    x * 3.0
}
