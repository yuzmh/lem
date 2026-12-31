// A mistake in a function that is first made while the types of its caller are tried.

struct Name { text: &str }

impl Drop for Name { fn drop(&mut self) {} }

struct All { name: Name }

impl All {
    fn twice(self) -> impl Iter<Name> {
        let name = self.name;
        yield name;
        yield name; //! has no value here
    }
}

fn caller() {
    let x = None == Some(1u64);

    for n in (All { name: Name { text: "a" } }).twice() {}
}
