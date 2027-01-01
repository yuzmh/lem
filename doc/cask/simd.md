# Vectors

On this page: computing with several numbers at once, on every processor.

LLVM already makes vectors of many [simple loops](../tool/perf.md#vectors). Use `Simd` where it does
not: for sums of floats, searches, and what moves numbers around.

## Simd

`Simd<T, N>` has `N` numbers of the type `T`, any integer of up to 64 bits or a float from `f16` to
`f64`. Operators compute with each of them by itself. No `use` is needed.

```rust
#[test]
fn four_at_once() {
    let a = Simd::of([1, 2, 3, 4]);
    let b = Simd::splat(10);

    same!(a + b, Simd::of([11, 12, 13, 14]));
    same!((a * b).sum(), 100);
}
```

`+ - * /` check what they do, as those of one number: the program ends if one result does not fit.
`+% -% *%` wrap around, and are the fastest for integers.

| Function                 | Result                                                   |
| ------------------------ | -------------------------------------------------------- |
| `Simd::splat(x)`         | `x` at all places                                        |
| `Simd::of([a, b])`       | these numbers                                            |
| `Simd::from(&a[i..])`    | the first `N` numbers of a slice, which has to have them |
| `v.put(&mut a[i..])`     | writes them there                                        |
| `array()`                | the numbers as an array                                  |
| `get(i)`, `with(i, x)`   | the number at `i`, and the same vector with another one  |
| `cast::<U>()`            | each number [`as`](../tour/numbers.md) a `U`             |
| `view::<U, M>()`         | the same bytes as `M` numbers `U`                        |
| `min max abs`            | of each number                                           |
| `add_sat sub_sat`        | stop at the ends of the type                             |
| `sqrt floor ceil trunc`  | of each float, also `round`                              |
| `sum product least most` | one number of all                                        |
| `<< n`, `>> n`           | shifts all by the same number of bits                    |

## A loop

Go through a slice in steps of `N`, and do the rest one by one:

```rust
fn dot(a: &[f32], b: &[f32]) -> f32 {
    let n = a.len().min(b.len());
    let mut all: Simd<f32, 8> = Simd::splat(0.0);
    let mut i = 0usize;

    while i + 8 <= n {
        all += Simd::from(&a[i..n]) * Simd::from(&b[i..n]);
        i += 8;
    }

    let mut sum = all.sum();

    while i < n {
        sum += a[i] * b[i];
        i += 1;
    }

    sum
}

#[test]
fn ten_numbers() {
    same!(dot(&[2.0; 10], &[3.0; 10]), 60.0);
}
```

The condition of the loop proves that both slices are long enough, so no check stays in it. With 32
numbers in place of 8, this is 9 times as fast as a loop over single numbers.

`sum` adds floats in pairs: each of the first half to one of the second, and so on. This order is
the same on all processors, but it is not that of a loop, so the last digits can differ from one.

## Questions

A comparison gives a `Mask<N>`, which has an answer for each number:

```rust
fn find(a: &[u8], x: u8) -> Option<usize> {
    let wanted: Simd<u8, 16> = Simd::splat(x);
    let mut i = 0usize;

    while i + 16 <= a.len() {
        if let Some(k) = wanted.same(Simd::from(&a[i..])).first() {
            return Some(i + k);
        }

        i += 16;
    }

    Some(i + a[i..].find(&x)?)
}

#[test]
fn finding() {
    same!(find("a text with more than sixteen bytes!".bytes(), '!'), Some(35));

    let a = Simd::of([1, -2, 3, -4]);

    same!(a.lt(Simd::splat(0)).pick(-a, a), a.abs());
}
```

| Function              | Result                                                   |
| --------------------- | -------------------------------------------------------- |
| `same differ`         | whether two numbers are equal, or not                    |
| `lt le gt ge`         | `<`, `<=`, `>` and `>=`                                  |
| `m.pick(a, b)`        | the numbers of `a` where the answer is true, else of `b` |
| `any() all() count()` | whether one or all are true, and how many                |
| `first()`             | the place of the first one                               |
| `bits()`              | a `u64` with a bit for each, for up to 64                |
| `& \| ^ !`            | of each answer                                           |

`a == b` asks whether two vectors are the same, and gives one `bool`.

## Other places

```rust
#[test]
fn places() {
    let a = Simd::of([1, 2, 3, 4]);
    let (low, high) = a.zip(Simd::splat(0));

    same!(a.reverse(), Simd::of([4, 3, 2, 1]));
    same!(a.shuffle([0, 0, 3]), Simd::of([1, 1, 4]));
    same!(low, Simd::of([1, 0, 2, 0]));
    same!(high, Simd::of([3, 0, 4, 0]));
    same!(Simd::gather(&[5, 6, 7], [2, 0]), Simd::of([7, 5]));
}
```

| Function                | Result                                                               |
| ----------------------- | -------------------------------------------------------------------- |
| `shuffle([..])`         | the numbers at these places; one instruction if the places are known |
| `reverse()`             | the last one first                                                   |
| `a.zip(b)`              | two vectors with the numbers of both in turns                        |
| `Simd::gather(a, [..])` | the elements of a slice with these indices                           |
| `v.scatter(a, [..])`    | writes each number to its index                                      |
| `v.start(a)`            | `v` with the first elements of a slice, as many as it has            |
| `v.put_if(m, a)`        | writes only where `m` is true                                        |

`gather`, `scatter` and `start` go through the numbers one by one.

## How many

A vector can be longer than a register of the processor, which then uses several. Two or four
registers are often faster than one, as the processor works on several at a time. `__lanes<T>()` is
the number of `T` in one register of the target:

```rust
const N: usize = __lanes::<f32>();

fn total(a: &[f32; 64]) -> f32 {
    let mut all: Simd<f32, { N }> = Simd::splat(0.0);

    for i in 0..64 / N {
        all += Simd::from(&a[i * N..]);
    }

    all.sum()
}

#[test]
fn sixty_four() {
    same!(total(&[0.5; 64]), 32.0);
}
```

This is 4 for `x86_64`, 8 with `-i avx2` and 16 with `-i avx512f`. The [cask's
file](../ref/cask.md) or [`#[target]`](../ref/attr.md#target) also allow more instructions. A
processor without vectors computes the same, number by number. Vectors whose length is only known
when the program runs, as SVE of Arm has them, are not used.
