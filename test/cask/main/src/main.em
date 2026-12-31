fn half(n: u32) -> Result<u32, u8> {
    if n % 2 == 0 { Ok(n / 2) } else { Err(1) }
}

fn main() -> Result<(), u8> {
    half(half(10)?)?;

    Ok(())
}
