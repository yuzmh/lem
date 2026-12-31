# A product of matrices

The sizes of a matrix are part of its type, so a product of matrices that do not fit together does
not compile.

## The type

`R` rows and `C` columns are [numbers in `<>`](../tour/generics.md#numbers-in).

## The product

An `R` by `K` matrix times a `K` by `C` matrix is `R` by `C`. The name `K` appears in both inputs,
so they must agree.

```rust
struct Matrix<R: usize, C: usize> {
    at: [[f64; C]; R],
}

fn times<R: usize, K: usize, C: usize>(a: &Matrix<R, K>, b: &Matrix<K, C>) -> Matrix<R, C> {
    let mut y = Matrix::<R, C> { at: [[0.0; C]; R] };

    for i in 0..R {
        for k in 0..K {
            for j in 0..C {
                y.at[i][j] += a.at[i][k] * b.at[k][j];
            }
        }
    }

    y
}

#[test]
fn identity() {
    let a = Matrix::<2, 2> { at: [[1.0, 2.0], [3.0, 4.0]] };
    let one = Matrix::<2, 2> { at: [[1.0, 0.0], [0.0, 1.0]] };

    assert!(times(&a, &one).at[1][0] == 3.0);
}
```

## The order of the loops

`j` is the innermost loop, so both rows are read in order from memory, and LLVM can turn the loop
into vector instructions. All indices are below their sizes, so no check stays in the loop.
