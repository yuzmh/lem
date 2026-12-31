use os::{env, heap, rand, time};

#[test]
fn memory() {
    #[unsafe(mem, ffi)]
    {
        let at = heap::malloc(8);
        let at = heap::realloc(at, 800);

        assert!(at as usize != 0);
        heap::free(at);
    }
}

#[test]
fn clocks_and_chance() {
    let from = time::now();
    let mut bytes = [0u8; 32];

    time::sleep(1000000);
    assert!(time::now() - from >= 1000000 && time::unix() > 0);
    rand::random(&mut bytes).get();
    assert!(bytes.iter().any(|x| *x != 0));
}

#[test]
fn variables() {
    let args = env::args();

    assert!(args.len() > 0 && env::var("LEM_NOT_THERE").none() && !env::marked("LEM_NOT_THERE"));
}
