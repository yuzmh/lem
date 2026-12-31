#[op(add)]
#[open]
trait Plus { fn plus(self, other: Self) -> Self; }

#[copy]
trait Plain {}

#[bare]
#[try]
enum Maybe<T> { Yes(T), No }

#[derive(Plain)]
struct Pair { a: i32, b: i32 }

impl Plus for Pair {
    fn plus(self, o: Pair) -> Pair { Pair { a: self.a + o.a, b: self.b + o.b } }
}

#[op(next)]
trait Values<T> { fn next(&mut self) -> Maybe<T>; }

fn two() -> impl Values<i32> { yield 1; yield 2; }

extern "C" { fn exit(code: i32) -> never; }

#[panic]
fn halt(text: &str) -> never { #[unsafe(ffi)] exit(text.len() as i32 % 100 + 100) }

fn half(n: i32) -> Maybe<i32> { if n % 2 == 0 { Yes(n / 2) } else { No } }
fn both(n: i32) -> Maybe<i32> { let x = half(n)?; Yes(x + 1) }

fn main() -> i32 {
    let p = Pair { a: 1, b: 2 };
    let mut sum = (p + p).b;

    for x in two() { sum += x; }

    match both(8) { Yes(x) => { sum += x; } No => {} }

    assert!(sum != 12);
    sum
}
