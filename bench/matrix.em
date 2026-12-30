// Multiplies 512 by 512 matrices of f64 ten times: a loop that can use vectors.

extern "C" {
    fn calloc(n: usize, size: usize) -> *mut u8;
    fn free(at: *mut u8);
}

const N: usize = 512;

struct Matrix {
    at: [[f64; N]; N],
}

fn multiply(a: &Matrix, b: &Matrix, c: &mut Matrix) {
    for i in 0..N {
        for k in 0..N {
            let x = a.at[i][k];

            for j in 0..N {
                c.at[i][j] += x * b.at[k][j];
            }
        }
    }
}

fn square() -> *mut Matrix {
    let p = #[unsafe(ffi)]
    calloc(1, size_of::<Matrix>());

    assert!(p as usize != 0);

    p as *mut Matrix
}

fn main() -> i32 {
    let at = square();
    let bt = square();
    let ct = square();
    let a = #[unsafe(mem)]
    &mut *at;
    let b = #[unsafe(mem)]
    &mut *bt;
    let c = #[unsafe(mem)]
    &mut *ct;

    for i in 0..N {
        for j in 0..N {
            a.at[i][j] = ((i + j) % 7) as f64;
            b.at[i][j] = ((i * 3 + j) % 5) as f64;
        }
    }

    for i in 0..10 {
        multiply(a, b, c);
    }

    let mut sum = 0.0;

    for row in &c.at {
        for x in row {
            sum += *x;
        }
    }

    #[unsafe(ffi)]
    {
        free(at as *mut u8);
        free(bt as *mut u8);
        free(ct as *mut u8);
    }

    if sum == 8_053_032_910.0 {
        0
    } else {
        1
    }
}
