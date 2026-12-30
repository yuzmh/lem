# Vectors

A `simd<T, N>` has `N` numbers of the type `T`, and computes with all of them at once:

```rust
#[test]
fn vectors() {
    let a = [1.0f32, 2.0, 3.0, 4.0] as simd<f32, 4>;
    let b = simd::<f32, 4>::splat(10.0);
    let c = (a * b + a) as [f32; 4];

    assert!(c[0] == 11.0 && c[3] == 44.0);
    assert!((a + b).sum() == 50.0 && a[2] == 3.0);
}
```

`T` is an integer, a float or `bool`. The vectors are those of LLVM, so they work on each processor:
if its registers are shorter than `N`, it takes several, and without vector instructions, single
numbers. `N` is best a power of two.

## Making and reading

| Written as               | Meaning                                            |
| ------------------------ | -------------------------------------------------- |
| `simd::<T, N>::splat(x)` | `x` in all places                                  |
| `a as simd<T, N>`        | from an array `[T; N]`                             |
| `v as [T; N]`            | to an array                                        |
| `simd::<T, N>::load(s)`  | the first `N` elements of a slice                  |
| `v.store(s)`             | writes to the first `N` elements of a `&mut` slice |
| `v[i]`                   | one element                                        |

`load` and `store` check the length of the slice, like an index does. The slice needs no alignment.

## Operators

| Operators         | For      | Result                              |
| ----------------- | -------- | ----------------------------------- |
| `+ - * /`         | floats   | element by element                  |
| `+% -% *%`        | integers | element by element, wrapping around |
| `== != < <= > >=` | all      | a `simd<bool, N>`                   |

Both sides have the same type. There is no `+` for integers, as an overflow in one place could not
end the program without a check of all.

## Functions

| Function                  | Result                                                   |
| ------------------------- | -------------------------------------------------------- |
| `v.sum()`, `v.product()`  | one number of all elements                               |
| `v.min()`, `v.max()`      | the smallest and the largest element                     |
| `v.sqrt()`, `v.abs()`     | element by element                                       |
| `v.fma(b, c)`             | `v * b + c`, rounded once                                |
| `v.swizzle([3, 2, 1, 0])` | the elements in another order. The places are constants. |
| `m.any()`, `m.all()`      | whether some or all of a `simd<bool, N>` are true        |
| `m.select(a, b)`          | from `a` where `m` is true, and from `b` elsewhere       |

```rust
#[test]
fn functions() {
    let a = [4, -2, 3, -8] as simd<i32, 4>;
    let zero = simd::<i32, 4>::splat(0);
    let positive = a > zero;

    assert!(positive.any() && !positive.all());
    assert!(positive.select(a, zero).sum() == 7);
    assert!(a.max() == 4 && a.abs().max() == 8);
    assert!(a.swizzle([3, 2, 1, 0])[0] == -8);
}
```

`sum` and `product` of floats add in any order, so their last digits can differ from those of a
loop.

## A whole loop

A loop takes `N` elements at a time, and the rest one by one:

```rust
#[pre(a.len() == b.len())]
fn dot(a: &[f32], b: &[f32]) -> f32 {
    let mut all = simd::<f32, 8>::splat(0.0);
    let mut i = 0;

    while i + 8 <= a.len() {
        let x = simd::<f32, 8>::load(&a[i..i + 8]);
        let y = simd::<f32, 8>::load(&b[i..i + 8]);

        all = x.fma(y, all);
        i += 8;
    }

    let mut sum = all.sum();

    while i < a.len() {
        sum += a[i] * b[i];
        i += 1;
    }

    sum
}

#[test]
fn dots() {
    assert!(dot(&[2.0; 19], &[0.5; 19]) == 19.0);
}
```

Try the plain loop first. LLVM makes vectors of many of them alone, and
[`#[vectorize]`](attributes.md#speed) asks for it. Longer vectors need a processor that has them:
`-a native`, or `cpu = native` in [`package.lem`](../tool/package.md#profiles).

The [feature](features.md) `simd` turns all of this off.
