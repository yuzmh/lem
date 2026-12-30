#[test]
fn asking() {
    assert!(Some(1).issome());
    assert!(Option::<u32>::None.isnone());
}

#[test]
fn taking_the_value_or_another() {
    same!(Some(3).get(), 3);
    same!(Some(3).expect("there"), 3);
    same!(Option::<u32>::None.or(4), 4);
    same!(Option::<u32>::None.orelse(|| 5), 5);
    same!(Option::<u32>::None.ordefault(), 0);
}

#[test(panic)]
fn getting_from_none_ends_the_program() {
    Option::<u32>::None.get();
}

#[test]
fn changing_what_is_in_it() {
    same!(Some(3u32).map(|x: u32| x + 1), Some(4));
    same!(
        Some(3u32).andthen(|x: u32| if x > 2 { Some(x) } else { None }),
        Some(3)
    );
    same!(Some(3u32).filter(|x: &u32| *x > 3), None);
}

#[test]
fn moving_values_in_and_out() {
    let mut x = Some(1u32);

    same!(x.take(), Some(1));
    same!(x, None);
    same!(x.replace(2), None);
    same!(x.replace(3), Some(2));

    if let Some(v) = x.asmut() {
        *v += 1;
    }

    same!(x.asref().map(|v: &u32| *v), Some(4));
}

#[test]
fn turning_into_a_result() {
    same!(Some(1).okor("no"), Ok(1));
    same!(Option::<u32>::None.okor("no"), Err("no"));
}

#[test]
fn comparing() {
    assert!(Some(1) < Some(2));
    assert!(Some(9) < None);
}
