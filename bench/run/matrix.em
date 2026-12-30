// Multiplies matrices of f64 with three plain loops.

struct Matrix {
    at: [[f64; 512]; 512],
}

static ONE: Matrix = Matrix {
    at: [[1.0; 512]; 512],
};

fn multiply(a: &Matrix, b: &Matrix, c: &mut Matrix) {
    for i in 0..512 {
        for k in 0..512 {
            let x = a.at[i][k];

            for j in 0..512 {
                c.at[i][j] = c.at[i][j] + x * b.at[k][j];
            }
        }
    }
}

fn main() -> i32 {
    let mut c = Matrix {
        at: [[0.0; 512]; 512],
    };

    for i in 0..20 {
        multiply(&ONE, &ONE, &mut c);
    }

    if c.at[511][511] == 10240.0 {
        0
    } else {
        1
    }
}
