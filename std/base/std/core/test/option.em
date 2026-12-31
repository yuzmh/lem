#[test]
fn what_is_there() {
    let a: Option<u32> = Some(2);
    let b: Option<u32> = None;

    assert!(a.is_some() && !a.is_none() && b.is_none() && !b.is_some());
    same!(a.get(), 2);
    same!(a.expect("there is one"), 2);
    same!(b.or(7), 7);
    same!(b.or_else(|| 8), 8);
    same!(b.or_default(), 0);
    same!(a.or_default(), 2);
}

#[test]
fn changes() {
    let mut a: Option<u32> = Some(2);

    same!(a.map(|x| x * 3), Some(6));
    same!(a.and_then(|x| if x > 1 { Some(x) } else { None }), Some(2));
    same!(a.filter(|x| *x > 5), None);

    if let Some(x) = a.as_mut() {
        *x = 9;
    }

    same!(a.as_ref(), Some(&9));
    same!(a.take(), Some(9));
    same!(a, None);
    same!(a.replace(1), None);
    same!(a.replace(2), Some(1));
    same!(a.ok_or("no"), Ok(2));
    same!(Option::<u32>::None.ok_or("no"), Err("no"));
}

#[test]
fn results() {
    let good: Result<u32, &str> = Ok(1);
    let bad: Result<u32, &str> = Err("bad");

    assert!(good.is_ok() && !good.is_err() && bad.is_err() && !bad.is_ok());
    same!(good.get(), 1);
    same!(bad.get_err(), "bad");
    same!(bad.or(5), 5);
    same!(bad.or_else(|e| e.len() as u32), 3);
    same!(bad.or_default(), 0);
    same!(good.map(|x| x + 1), Ok(2));
    same!(bad.map_err(|e| e.len()), Err(3));
    same!(good.and_then(|x| Result::<u32, &str>::Ok(x + 1)), Ok(2));
    same!(good.ok(), Some(1));
    same!(bad.err(), Some("bad"));
    assert!(good.as_ref() == Ok(&1) && bad.ok() == None);
}

#[test(panic)]
fn nothing_to_get() {
    Option::<u32>::None.get();
}

#[test(panic)]
fn an_error_to_get() {
    Result::<u32, u32>::Err(1).get();
}
