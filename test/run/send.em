// What other threads can have.

use alloc::Box;
use alloc::Map;
use alloc::Rc;
use alloc::Str;
use alloc::Vec;

struct Node {
    x: u32,
    next: Option<Box<Node>>,
}

// Two that contain each other.
enum Tree {
    Leaf(Str),
    Many(Vec<Tree>),
}

struct Handle {
    at: *mut u8,
}

#[unsafe(mem)]
impl Send for Handle {}

struct Held<T> {
    at: *const T,
    n: u8,
}

// Only for one choice.
#[unsafe(mem)]
impl Send for Held<u8> {}

trait Job: Send {
    fn run(&self) -> u32;
}

impl Job for Node {
    fn run(&self) -> u32 {
        self.x
    }
}

static NAMES: [&str; 2] = ["a", "b"];
static COUNT: Atomic<u32> = Atomic::new(0);

fn send<T: Send>(x: T) -> T {
    x
}

fn start<F: fn() -> u32 + Send>(f: F) -> u32 {
    f()
}

fn below(n: u32) -> impl Iter<u32> {
    let all = Box::new(n);

    for i in 0..*all {
        yield i;
    }
}

#[test]
fn parts() {
    let x = 3u32;
    let s = Str::from("abc");

    send((1u8, "a", &x, [1.0f32; 2], Some(true)));
    send(Node { x: 1, next: None });
    send(Tree::Many(Vec::new()));
    send(Map::<Str, Vec<u8>>::new());
    send(&COUNT);
    send(Handle { at: core::ptr::null_mut() });
    send(Held::<u8> { at: core::ptr::null(), n: 1 });
    send(parts);

    assert!(start(|| x + s.len() as u32) == 6);
    assert!(send(below(4)).sum() == 6);
}

#[test]
fn objects() {
    let job: Box<dyn Job> = send(Box::new(Node { x: 7, next: None }));

    assert!(send(job).run() == 7 && NAMES[1].len() == 1);
}
