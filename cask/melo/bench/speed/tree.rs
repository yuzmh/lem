// Builds, walks and frees binary trees: one allocation for each node.

struct Node {
    left: Option<Box<Node>>,
    right: Option<Box<Node>>,
}

fn build(depth: u32) -> Box<Node> {
    let child = || (depth > 0).then(|| build(depth - 1));

    Box::new(Node {
        left: child(),
        right: child(),
    })
}

fn count(n: &Option<Box<Node>>) -> u64 {
    match n {
        Some(n) => 1 + count(&n.left) + count(&n.right),
        None => 0,
    }
}

fn main() {
    let mut all = 0;
    let kept = Some(build(16));

    for _ in 0..100 {
        all += count(&Some(build(15)));
    }

    all += count(&kept);

    std::process::exit((all != 6_684_571) as i32);
}
