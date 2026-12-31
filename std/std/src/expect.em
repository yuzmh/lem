// Values that have to be there, and what to say if they are not.

impl Option<T> {
    pub fn expect(self, why: &str) -> T {
        match self {
            Some(x) => x,
            None => {
                eprintln!(why);
                panic!()
            },
        }
    }
}

impl Result<T, E> {
    pub fn expect(self, why: &str) -> T {
        match self {
            Ok(x) => x,
            Err(e) => {
                eprintln!(why, ": ", e);
                panic!()
            },
        }
    }
}
