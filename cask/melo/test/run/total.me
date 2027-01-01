// Totals of loops, `%` of floats, and slices that are compared by their bytes.

#[no_panic]
fn total(a: &[u8]) -> u64 {
    let mut n = 0u64;

    for c in a {
        n += *c as u64;
    }

    n
}

#[no_panic]
fn count(a: &[[u8; 4]]) -> usize {
    let mut n = 0usize;

    for row in a {
        for c in row {
            if *c == 1 {
                n += 1;
            }
        }
    }

    n
}

#[test]
fn totals() {
    assert!(total(&[200, 100, 255]) == 555);
    assert!(count(&[[1, 2, 1, 0], [0, 0, 1, 1]]) == 4);
}

fn rest(a: f64, b: f64) -> f64 {
    a % b
}

fn rest32(a: f32, b: f32) -> f32 {
    a % b
}

#[test]
fn floats() {
    assert!(rest(5.5, 2.0) == 1.5 && rest(-5.5, 2.0) == -1.5 && rest(5.5, -2.0) == 1.5);
    assert!(rest(1.0e300, 3.0) < 3.0 && rest(3.0, 1.0e300) == 3.0);
    assert!(rest32(7.25, 2.0) == 1.25);

    let none = rest(1.0, 0.0);

    assert!(none != none);
}

fn same(a: &[i32], b: &[i32]) -> bool {
    a == b
}

fn less(a: &[i8], b: &[i8]) -> bool {
    a < b
}

fn same_floats(a: &[f64], b: &[f64]) -> bool {
    a == b
}

#[test]
fn slices() {
    assert!(same(&[1, 2, 3], &[1, 2, 3]) && !same(&[1, 2, 3], &[1, 2, 4]) && !same(&[1], &[1, 2]));
    assert!(less(&[-1], &[1]) && !less(&[1], &[-1]) && less(&[1], &[1, 0]));
    assert!(same_floats(&[0.0], &[-0.0]));
}
