# A checksum from a table

CRC-32 is a checksum that many file formats use. It is fast with a table of 256 numbers, which the
[compiler can compute](../tour/consts.md) once, so the program only holds the result.

## 1. The table

A `const fn` runs in the compiler. For each byte value, it divides eight times by the polynomial of
CRC-32, `0xedb88320`.

## 2. Keep it

`static TABLE` calls the function at compile time and stores the result in the program.

## 3. Use it

Each byte of the input selects one entry. The index is `& 255`, so it is always below 256, and
`#[no_panic]` is proven.

## The whole program

```rust
const fn table() -> [u32; 256] {
    let mut all = [0u32; 256];

    for i in 0..256 {
        let mut c = i as u32;

        for k in 0..8 {
            c = if c & 1 == 1 {
                0xedb88320 ^ (c >> 1)
            } else {
                c >> 1
            };
        }

        all[i] = c;
    }

    all
}

static TABLE: [u32; 256] = table();

#[no_panic]
fn crc32(bytes: &[u8]) -> u32 {
    let mut c = 0xffff_ffffu32;

    for b in bytes {
        c = TABLE[((c ^ *b as u32) & 255) as usize] ^ (c >> 8);
    }

    !c
}

#[test]
fn checks() {
    assert!(crc32("123456789".bytes()) == 0xcbf43926);
}
```

`0xcbf43926` is the known result for the text `123456789`.
