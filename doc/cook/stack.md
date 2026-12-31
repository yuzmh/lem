# A stack on the heap

[`Vec`](../cask/vec.md) does this already. Writing one shows how a type owns memory that the
compiler cannot follow.

## 1. The fields

The stack has a pointer to memory, the number of elements, and the room. The invariant says that the
number never exceeds the room.

```text
#[inv(self.len <= self.cap)]
struct Stack<T> {
    at: *mut T,
    len: usize,
    cap: usize,
}
```

## 2. Memory

`heap::get::<T>(n)` gives room for `n` values, and `heap::give` returns it. Both come from
`alloc::heap`.

## 3. push and pop

`push` writes into the next free place with `write`, which does not end what was there before,
since nothing was. `pop` takes the last value out with `read`, which moves it. Both need
`#[unsafe(mem)]`, since the pointer is not checked.

## 4. Clean up

The compiler knows nothing of what lies behind a pointer. So `drop` pops every element first, which
ends each of them, and then gives the memory back.

## 5. Look at it

`all` gives a slice. Its result borrows the stack, so nobody can `push` while a slice is in use.

## The whole program

```rust
use alloc::heap;

#[inv(self.len <= self.cap)]
struct Stack<T> {
    at: *mut T,
    len: usize,
    cap: usize,
}

impl Stack<T> {
    fn new(cap: usize) -> Self {
        Self { at: heap::get::<T>(cap), len: 0, cap }
    }

    fn push(&mut self, x: T) -> bool {
        if self.len == self.cap {
            return false;
        }

        #[unsafe(mem)]
        self.at.at(self.len).write(x);
        self.len += 1;

        true
    }

    fn pop(&mut self) -> Option<T> {
        if self.len == 0 {
            return None;
        }

        self.len -= 1;
        Some(
            #[unsafe(mem)]
            self.at.at(self.len).read(),
        )
    }

    fn all(&self) -> &[T] {
        #[unsafe(mem)]
        __slice(self.at, self.len)
    }
}

impl Drop for Stack<T> {
    fn drop(&mut self) {
        while let Some(x) = self.pop() {}

        #[unsafe(mem)]
        heap::give(self.at, self.cap);
    }
}

#[test]
fn stacks() {
    let words = [3u32, 1, 2];
    let mut s = Stack::<&u32>::new(2);

    assert!(s.push(&words[0]) && s.push(&words[1]) && !s.push(&words[2]));
    assert!(*s.all()[0] == 3);
    same!(s.pop(), Some(&1));
}
```
