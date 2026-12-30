fn half(n: u32) -> Result<u32, &str> {
    if n % 2 == 0 {
        Ok(n / 2)
    } else {
        Err("odd")
    }
}

#[test]
fn asking() {
    assert!(half(2).isok());
    assert!(half(3).iserr());
}

#[test]
fn taking_a_side() {
    same!(half(4).get(), 2);
    same!(half(4).expect("even"), 2);
    same!(half(3).geterr(), "odd");
    same!(half(3).or(9), 9);
    same!(half(3).orelse(|why: &str| why.len() as u32), 3);
    same!(half(3).ordefault(), 0);
    same!(half(4).ok(), Some(2));
    same!(half(3).err(), Some("odd"));
}

#[test]
fn changing_a_side() {
    same!(half(4).map(|x: u32| x + 1), Ok(3));
    same!(half(3).maperr(|why: &str| why.len()), Err(3));
    same!(half(4).andthen(|x: u32| half(x)), Ok(1));
    same!(half(6).andthen(|x: u32| half(x)), Err("odd"));
}

#[test]
fn borrowing_a_side() {
    let mut x = half(4);

    if let Ok(v) = x.asmut() {
        *v = 10;
    }

    same!(x.asref().map(|v: &u32| *v), Ok(10));
}
