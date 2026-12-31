// Hashes 64 MB with SHA-256: integer arithmetic and rotations.

extern "C" {
    fn malloc(size: usize) -> *mut u8;
    fn free(at: *mut u8);
}

const SIZE: usize = 67_108_864;

const K: [u32; 64] = [
    0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
    0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
    0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
    0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
    0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
    0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
    0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
    0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2,
];

fn turn(x: u32, n: u32) -> u32 {
    x >> n | x << (32 - n)
}

fn block(h: &mut [u32; 8], p: &[u8; 64]) {
    let mut w = [0u32; 64];

    for i in 0..16 {
        w[i] = (p[4 * i] as u32) << 24
            | (p[4 * i + 1] as u32) << 16
            | (p[4 * i + 2] as u32) << 8
            | p[4 * i + 3] as u32;
    }

    for i in 16..64 {
        let x = w[i - 15];
        let y = w[i - 2];

        w[i] = w[i - 16]
            +% w[i - 7]
            +% (turn(x, 7) ^ turn(x, 18) ^ x >> 3)
            +% (turn(y, 17) ^ turn(y, 19) ^ y >> 10);
    }

    let mut a = h[0];
    let mut b = h[1];
    let mut c = h[2];
    let mut d = h[3];
    let mut e = h[4];
    let mut f = h[5];
    let mut g = h[6];
    let mut j = h[7];

    for i in 0..64 {
        let s = turn(e, 6) ^ turn(e, 11) ^ turn(e, 25);
        let one = j +% s +% ((e & f) ^ (!e & g)) +% K[i] +% w[i];
        let t = turn(a, 2) ^ turn(a, 13) ^ turn(a, 22);
        let two = t +% ((a & b) ^ (a & c) ^ (b & c));

        j = g;
        g = f;
        f = e;
        e = d +% one;
        d = c;
        c = b;
        b = a;
        a = one +% two;
    }

    h[0] = h[0] +% a;
    h[1] = h[1] +% b;
    h[2] = h[2] +% c;
    h[3] = h[3] +% d;
    h[4] = h[4] +% e;
    h[5] = h[5] +% f;
    h[6] = h[6] +% g;
    h[7] = h[7] +% j;
}

fn main() -> i32 {
    let p = #[unsafe(ffi)]
    malloc(SIZE);

    assert!(p as usize != 0);

    let data = #[unsafe(mem)]
    __slice_mut(p, SIZE);

    for i in 0..data.len() {
        data[i] = (i *% 31 +% (i >> 8)) as u8;
    }

    let mut h = [
        0x6a09e667u32,
        0xbb67ae85,
        0x3c6ef372,
        0xa54ff53a,
        0x510e527f,
        0x9b05688c,
        0x1f83d9ab,
        0x5be0cd19,
    ];

    // Without padding: only whole blocks.
    for i in 0..SIZE / 64 {
        let at = #[unsafe(mem)]
        &*(p.at(i *% 64) as *const [u8; 64]);

        block(&mut h, at);
    }

    #[unsafe(ffi)]
    free(p);

    if h[0] == 0xb76c901e {
        0
    } else {
        1
    }
}
