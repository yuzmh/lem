// The terminal.

#[test]
fn printing_long_and_short_pieces() {
    let long = [120u8; 700];

    println!(core::utf8::check(&long).get(), " ", 1);
    eprint!("short ", 2.5, "\n");
    print!();
    std::flush();
}
