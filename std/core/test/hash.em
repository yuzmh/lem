#[test]
fn equal_values_have_equal_hashes() {
    same!("abc".hash(1), "abc".hash(1));
    same!((1u8, 2u8).hash(0), (1u8, 2u8).hash(0));
}

#[test]
fn the_seed_counts() {
    differ!("abc".hash(1), "abc".hash(2));
    differ!(3u32.hash(1), 3u32.hash(2));
}

#[test]
fn the_order_of_parts_counts() {
    differ!([1u8, 2].hash(0), [2u8, 1].hash(0));
    differ!("ab".hash(0), "ba".hash(0));
}

#[test]
fn every_length_and_every_byte_counts() {
    let mut all = [0u8; 80];
    let mut seen = [0u64; 81];

    for n in 0..81usize {
        seen[n] = hash::bytes(&all[0..n], 0);

        for k in 0..n {
            differ!(seen[n], seen[k]);
        }
    }

    let plain = hash::bytes(&all, 0);

    for i in 0..80usize {
        all[i] = 1;
        differ!(hash::bytes(&all, 0), plain);
        all[i] = 0;
    }
}

const KNOWN: u64 = "a constant text of more than sixteen bytes".hash(0);

#[test]
fn hashes_of_constants_are_those_of_the_program() {
    same!("a constant text of more than sixteen bytes".hash(0), KNOWN);
}
