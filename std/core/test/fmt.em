use core::fmt::Buffer;

fn shows<T: Debug>(x: &T, want: &str) -> bool {
    let mut to = Buffer::<128>::new();

    x.debug(&mut to);
    to.text() == want
}

#[test]
fn whole_numbers() {
    assert!(shows(&0u8, "0"));
    assert!(shows(&-128i8, "-128"));
    assert!(shows(&18446744073709551615u64, "18446744073709551615"));
    assert!(shows(&-9223372036854775808i64, "-9223372036854775808"));
}

#[test]
fn numbers_of_128_bits() {
    assert!(shows(
        &10000000000000000000000u128,
        "10000000000000000000000"
    ));
    assert!(shows(
        &340282366920938463463374607431768211455u128,
        "340282366920938463463374607431768211455"
    ));
    assert!(shows(
        &i128::minvalue(),
        "-170141183460469231731687303715884105728"
    ));
}

#[test]
fn values_of_other_kinds() {
    assert!(shows(&true, "true"));
    assert!(shows(&"text", "text"));
    assert!(shows(&[1u8, 2], "[1, 2]"));
    assert!(shows(&(1u8, "a"), "(1, a)"));
    assert!(shows(&Some(Ok::<u8, u8>(1)), "Some(Ok(1))"));
}

#[derive(Debug)]
struct Point {
    x: i32,
    y: i32,
}

#[derive(Debug)]
enum Shape {
    Dot,
    Line(u8, u8),
    Box { at: Point },
}

#[test]
fn derived_texts() {
    assert!(shows(&Point { x: 1, y: -2 }, "Point { x: 1, y: -2 }"));
    assert!(shows(&Shape::Dot, "Dot"));
    assert!(shows(&Shape::Line(1, 2), "Line(1, 2)"));
    assert!(shows(
        &Shape::Box {
            at: Point { x: 0, y: 0 }
        },
        "Box { at: Point { x: 0, y: 0 } }"
    ));
}

#[test]
fn pointers_are_written_in_hex() {
    let mut to = Buffer::<32>::new();

    write!(&mut to, ptr::null::<u8>());

    same!(to.bytes().len(), 2 + 2 * size_of::<usize>());
    assert!(to.text().startswith("0x0000"));
}

#[test]
fn writing_several_values() {
    let mut to = Buffer::<32>::new();

    write!(&mut to, "a", 1);
    writeln!(&mut to, " b", 2);
    same!(to.text(), "a1 b2\n");
    to.clear();
    same!(to.text(), "");
}

#[test]
fn a_full_buffer_cuts_at_a_character() {
    let mut to = Buffer::<4>::new();

    write!(&mut to, "abc");
    assert!(!to.iscut());
    write!(&mut to, "é");
    assert!(to.iscut());
    same!(to.bytes().len(), 4);
    same!(to.text(), "abc");
}

#[test]
fn dbg_passes_the_value_on() {
    same!(dbg!(2 + 3), 5);
}

#[test(panic)]
fn same_ends_the_program_on_two_values() {
    same!(1, 2);
}

#[test(panic)]
fn differ_ends_the_program_on_one_value() {
    differ!(1, 1);
}

#[test(panic)]
fn todo_ends_the_program() {
    todo!();
}
