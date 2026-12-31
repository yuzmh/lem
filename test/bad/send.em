// What other threads cannot have.

use alloc::Box;
use alloc::Rc;
use alloc::Vec;

struct Handle {
    at: *mut u8,
}

struct Deep {
    all: Vec<(u8, Option<Handle>)>,
}

struct Held<T> {
    at: *const T,
}

#[unsafe(mem)]
impl Send for Held<T> {}

struct Plain {
    at: *const u8,
}

impl Send for Plain {} //! needs `#[unsafe(mem)]`

#[unsafe(ffi)]
impl Send for Deep {} //! needs `#[unsafe(mem)]`

#[unsafe(mem)] //! `unsafe` has no meaning here
impl Plain {}

#[forbid(unsafe)]
mod safe {
    struct Inner {
        at: *const u8,
    }

    #[unsafe(mem)]
    impl Send for Inner {} //! `mem` is forbidden here
}

trait Job: Send {}

impl Job for Handle {} //! other threads cannot have a `Handle`

trait Show {}

static BAD: Handle = Handle { at: 0usize as *mut u8 }; //! other threads cannot have a `Handle`

fn send<T: Send>(x: T) {}

fn pointer() {
    send(3usize as *mut u8); //! other threads cannot have a `*mut u8`
}

fn deep(d: &Deep) {
    send(d); //! because of the `*mut u8` in it
}

fn counted(r: Rc<u32>) {
    send(r); //! because of the `*mut
}

fn object(o: &dyn Show) {
    send(o); //! because of the `dyn Show` in it
}

fn promised(h: Held<Handle>) {
    send(h); //! because of the `*mut u8` in it
}

fn function(f: Box<dyn fn()>) {
    send(f); //! because of the `dyn fn()` in it
}

fn taken(r: Rc<u32>) {
    send(|| *r); //! because of the `*mut
}

fn below(r: Rc<u32>) -> impl Iter<u32> {
    for i in 0..*r {
        yield i;
    }
}

fn made(r: Rc<u32>) {
    send(below(r)); //! because of the `*mut
}
