// Builds, walks and frees binary trees: one allocation for each node.

extern "C" {
    fn malloc(size: usize) -> *mut u8;
    fn free(at: *mut u8);
}

struct Node {
    left: *mut Node,
    right: *mut Node,
}

fn build(depth: u32) -> *mut Node {
    let n = #[unsafe(ffi)]
    malloc(size_of::<Node>()) as *mut Node;

    assert!(n as usize != 0);

    let left = child(depth);
    let right = child(depth);

    #[unsafe(mem)]
    n.write(Node { left, right });

    n
}

fn child(depth: u32) -> *mut Node {
    if depth > 0 {
        build(depth - 1)
    } else {
        0usize as *mut Node
    }
}

#[unsafe(mem)]
fn count(n: *mut Node) -> u64 {
    if n as usize == 0 {
        return 0;
    }

    #[unsafe(mem)]
    {
        let node = &*n;

        1 +% count(node.left) +% count(node.right)
    }
}

#[unsafe(mem)]
fn drop(n: *mut Node) {
    if n as usize == 0 {
        return;
    }

    #[unsafe(mem, ffi)]
    {
        drop((*n).left);
        drop((*n).right);
        free(n as *mut u8);
    }
}

fn main() -> i32 {
    let mut all = 0u64;
    let kept = build(16);

    for i in 0..100 {
        let t = build(15);

        #[unsafe(mem)]
        {
            all += count(t);
            drop(t);
        }
    }

    #[unsafe(mem)]
    {
        all += count(kept);
        drop(kept);
    }

    if all == 6_684_571 {
        0
    } else {
        1
    }
}
