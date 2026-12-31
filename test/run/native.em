// The functions of the compiler, at run time and while it compiles.

const BITS: u32 = __clz(1u16) + __ctz(8u64) + __popcount(255i32) + __clz(0u128);
const SW: u32 = __bswap(0x01020304u32);
const FL: f64 = __floor(-1.5f64);

fn far(x: u32) -> u32 {
    core::mem::keep(x)
}

#[test]
fn bits_are_the_same_at_run_time() {
    same!(BITS, 15 + 3 + 8 + 128);
    same!(__clz(far(1) as u16) + __ctz(far(8) as u64) + __popcount(far(255) as i32)
        + __clz(far(0) as u128), BITS);
    same!(__bswap(far(0x01020304)), SW);
    same!(SW, 0x04030201);
    same!(__bitrev(far(1)), 1u32 << 31);
    same!(__rotl(far(0x80000001), 1), 3);
    same!(__rotr(far(3), 33), 0x80000001);
    same!(__bswap(far(7) as u8), 7);
}

#[test]
fn integers() {
    let (a, b) = __add_over(far(0xffffffff), 2);
    assert!(a == 1 && b);
    let (a, b) = __mul_over(far(7) as i8, -20);
    assert!(a == (7i32 * -20) as u8 as i8 && b);
    same!(__add_sat(far(100) as i8, 100), 127);
    same!(__sub_sat(far(0) as i8 - 100, 100), -128);
    same!(__sub_sat(far(1), 2), 0);
    same!(__min(far(1) as i32 - 2, 5), -1);
    same!(__max(far(1), 5), 5);
}

macro rounds(t: Type) -> Expr {
    quote {
        {
            let all = [0.0 as $t, -0.0, 0.5, -0.5, 1.5, -1.5, 2.5, -2.5, 0.49999997, 1e30, -7.0, 8388607.5];
            let floor = [0.0 as $t, -0.0, 0.0, -1.0, 1.0, -2.0, 2.0, -3.0, 0.0, 1e30, -7.0, __floor(8388607.5 as $t)];
            let even = [0.0 as $t, -0.0, 0.0, -0.0, 2.0, -2.0, 2.0, -2.0, 0.0, 1e30, -7.0, __even(8388607.5 as $t)];
            let round = [0.0 as $t, -0.0, 1.0, -1.0, 2.0, -2.0, 3.0, -3.0, 0.0, 1e30, -7.0, __round(8388607.5 as $t)];
            for i in 0..all.len() {
                let x = core::mem::keep(all[i]);
                same!(__floor(x), floor[i]);
                same!(1.0 / __floor(x), 1.0 / floor[i]);
                same!(__ceil(x), -__floor(-x));
                same!(1.0 / __even(x), 1.0 / even[i]);
                same!(1.0 / __round(x), 1.0 / round[i]);
                same!(__abs(__trunc(x)), __floor(__abs(x)));
            }
            let nan = core::mem::keep(0.0 as $t) / 0.0;
            assert!(__floor(nan) != __floor(nan) && __even(nan) != __even(nan));
        }
    }
}

#[test]
fn floats() {
    rounds!(f32);
    rounds!(f64);
    same!(FL, -2.0);
    same!(__sqrt(far(9) as f64), 3.0);
}

#[test]
fn machine() {
    let mut all = [1u8; 40];
    #[unsafe(mem)]
    __fill(&mut all as *mut u8, 7, 39);
    assert!(all[38] == 7 && all[39] == 1);
    __prefetch(&all as *const u8);
    __pause();
    let t = __cycles();
    assert!(__cycles() >= t);
    if __unlikely(far(1) == 2) {
        __trap();
    }
    if far(1) == 2 {
        #[unsafe(mem)]
        __unreachable();
    }
}
