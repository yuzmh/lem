// Multiplies 512 by 512 matrices of f64 ten times: a loop that can use vectors.

const N: usize = 512;

type Row = [f64; N];

fn multiply(a: &[Row], b: &[Row], c: &mut [Row]) {
    for (into, from) in c.iter_mut().zip(a) {
        for (&x, by) in from.iter().zip(b) {
            for (y, &z) in into.iter_mut().zip(by) {
                *y += x * z;
            }
        }
    }
}

fn main() {
    let (mut a, mut b, mut c) = (vec![[0.0; N]; N], vec![[0.0; N]; N], vec![[0.0; N]; N]);

    for i in 0..N {
        for j in 0..N {
            a[i][j] = ((i + j) % 7) as f64;
            b[i][j] = ((i * 3 + j) % 5) as f64;
        }
    }

    for _ in 0..10 {
        multiply(&a, &b, &mut c);
    }

    let sum: f64 = c.iter().flatten().sum();

    std::process::exit((sum != 8_053_032_910.0) as i32);
}
