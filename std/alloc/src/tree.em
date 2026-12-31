// A map in the order of its keys: a B-tree, whose nodes hold up to 15 entries side by side.

use core::fmt::Write;

// The most entries of a node. All but the root have at least half of them.
const MOST: usize = 15;
const LEAST: usize = MOST / 2;

struct Node<K, V> {
    pairs: Vec<(K, V)>,
    // None for a leaf, and else one more than there are entries: the keys below `kids[i]` come
    // before `pairs[i]`, and those below `kids[i + 1]` behind it.
    kids: Vec<Node<K, V>>,
}

pub struct Tree<K, V> {
    root: Node<K, V>,
    len: usize,
}

impl Node<K, V> {
    fn new() -> Self {
        Self { pairs: Vec::new(), kids: Vec::new() }
    }

    // `Ok` has the index of the entry with `key`, and `Err` that of the kid that may have it.
    fn find<Q: Order>(&self, key: &Q) -> Result<usize, usize> {
        for i in 0..self.pairs.len() {
            let k: &Q = &self.pairs[i].0;

            match k <=> key {
                Less => {},
                Same => return Ok(i),
                Greater => return Err(i),
            }
        }

        Err(self.pairs.len())
    }

    // Puts an entry in, and returns the value from before.
    fn put(&mut self, key: K, value: V) -> Option<V> {
        let i = match self.find::<K>(&key) {
            Ok(i) => return Some(replace(&mut self.pairs[i].1, value)),
            Err(i) => i,
        };

        if self.kids.empty() {
            self.pairs.insert(i, (key, value));
            return None;
        }

        let old = self.kids[i].put(key, value);

        self.split(i);
        old
    }

    // Halves the kid `i` if it has too many entries.
    fn split(&mut self, i: usize) {
        let kid = &mut self.kids[i];
        let n = kid.pairs.len();

        if n <= MOST {
            return;
        }

        let half = n / 2;
        let right = kid.pairs.drain(half + 1, n);
        let middle = kid.pairs.pop().get();
        let below = if kid.kids.empty() {
            Vec::new()
        } else {
            let m = kid.kids.len();

            kid.kids.drain(half + 1, m)
        };

        self.pairs.insert(i, middle);
        self.kids.insert(i + 1, Node { pairs: right, kids: below });
    }

    // Fills the kid `i` if it has too few entries, from a neighbour or by joining one.
    fn fill(&mut self, i: usize) {
        if self.kids[i].pairs.len() >= LEAST {
            return;
        }

        // The entry `at` stands between the kids `at` and `at + 1`.
        let at = if i > 0 { i - 1 } else { 0 };
        let (left, right) = self.kids.split(at + 1);
        let (left, right) = (&mut left[at], &mut right[0]);

        if i > at && left.pairs.len() > LEAST {
            let down = replace(&mut self.pairs[at], left.pairs.pop().get());

            right.pairs.insert(0, down);

            if let Some(kid) = left.kids.pop() {
                right.kids.insert(0, kid);
            }
        } else if i == at && right.pairs.len() > LEAST {
            let down = replace(&mut self.pairs[at], right.pairs.remove(0));

            left.pairs.push(down);

            if !right.kids.empty() {
                left.kids.push(right.kids.remove(0));
            }
        } else {
            let mut gone = self.kids.remove(at + 1);
            let kid = &mut self.kids[at];

            kid.pairs.push(self.pairs.remove(at));
            kid.pairs.append(&mut gone.pairs);
            kid.kids.append(&mut gone.kids);
        }
    }

    // Takes the last entry out of this node or of what is below it.
    fn pop(&mut self) -> (K, V) {
        if self.kids.empty() {
            return self.pairs.pop().get();
        }

        let i = self.kids.len() - 1;
        let pair = self.kids[i].pop();

        self.fill(i);
        pair
    }

    fn remove<Q: Order>(&mut self, key: &Q) -> Option<(K, V)> {
        match self.find::<Q>(key) {
            Ok(i) => {
                if self.kids.empty() {
                    return Some(self.pairs.remove(i));
                }

                // The entry before it, which is in a leaf, takes its place.
                let before = self.kids[i].pop();
                let pair = replace(&mut self.pairs[i], before);

                self.fill(i);
                Some(pair)
            },
            Err(i) => {
                if self.kids.empty() {
                    return None;
                }

                let pair = self.kids[i].remove::<Q>(key)?;

                self.fill(i);
                Some(pair)
            },
        }
    }
}

impl Tree<K, V> {
    // An empty map, which needs no memory yet.
    pub const fn new() -> Self {
        Self { root: Node { pairs: Vec::new(), kids: Vec::new() }, len: 0 }
    }

    // A map of the pairs that a generator gives. The last value of a key counts.
    pub fn from<G: Iter<(K, V)>>(all: G) -> Self {
        let mut tree = Self::new();

        for (key, value) in all {
            tree.put(key, value);
        }

        tree
    }

    pub const fn len(&self) -> usize {
        self.len
    }

    pub const fn empty(&self) -> bool {
        self.len == 0
    }

    pub fn clear(&mut self) {
        self.root = Node::new();
        self.len = 0;
    }

    pub fn get<Q: Order>(&self, key: &Q) -> Option<&V> {
        let mut node: &Node<K, V> = &self.root;

        loop {
            match node.find::<Q>(key) {
                Ok(i) => return Some(&node.pairs[i].1),
                Err(i) => {
                    if node.kids.empty() {
                        return None;
                    }

                    node = &node.kids[i];
                },
            }
        }
    }

    pub fn get_mut<Q: Order>(&mut self, key: &Q) -> Option<&mut V> {
        let mut node = &mut self.root;

        loop {
            match node.find::<Q>(key) {
                Ok(i) => return Some(&mut node.pairs[i].1),
                Err(i) => {
                    if node.kids.empty() {
                        return None;
                    }

                    node = &mut node.kids[i];
                },
            }
        }
    }

    pub fn has<Q: Order>(&self, key: &Q) -> bool {
        self.get::<Q>(key).some()
    }

    // Puts `value` under `key`, and returns what was there.
    pub fn put(&mut self, key: K, value: V) -> Option<V> {
        let old = self.root.put(key, value);

        if old.none() {
            self.len += 1;
        }

        // A root that is too large gets a new one above it.
        if self.root.pairs.len() > MOST {
            let below = replace(&mut self.root, Node::new());

            self.root.kids.push(below);
            self.root.split(0);
        }

        old
    }

    // Takes the value under `key` out.
    pub fn remove<Q: Order>(&mut self, key: &Q) -> Option<V> {
        let (_, value) = self.root.remove::<Q>(key)?;

        self.len -= 1;

        if self.root.pairs.empty() && !self.root.kids.empty() {
            let below = self.root.kids.pop().get();

            self.root = below;
        }

        Some(value)
    }

    // The entry with the smallest key.
    pub fn first(&self) -> Option<(&K, &V)> {
        let mut node: &Node<K, V> = &self.root;

        while !node.kids.empty() {
            node = &node.kids[0];
        }

        let pair = node.pairs.first()?;

        Some((&pair.0, &pair.1))
    }

    // The entry with the largest key.
    pub fn last(&self) -> Option<(&K, &V)> {
        let mut node: &Node<K, V> = &self.root;

        while !node.kids.empty() {
            node = &node.kids[node.kids.len() - 1];
        }

        let pair = node.pairs.last()?;

        Some((&pair.0, &pair.1))
    }

    // Each key with its value, in the order of the keys.
    pub fn iter(&self) -> impl Iter<(&K, &V)> {
        let mut way: Vec<(&Node<K, V>, usize)> = Vec::new();
        let mut node: &Node<K, V> = &self.root;

        // The way down to the first entry, with the index of the next one in each node.
        loop {
            way.push((node, 0usize));

            if node.kids.empty() {
                break;
            }

            node = &node.kids[0];
        }

        for x in walk(way) {
            yield x;
        }
    }

    // The same from the first key that is not before `key`.
    pub fn since<Q: Order>(&self, key: &Q) -> impl Iter<(&K, &V)> {
        let mut way: Vec<(&Node<K, V>, usize)> = Vec::new();
        let mut node: &Node<K, V> = &self.root;

        loop {
            match node.find::<Q>(key) {
                Ok(i) => {
                    way.push((node, i));
                    break;
                },
                Err(i) => {
                    way.push((node, i));

                    if node.kids.empty() {
                        break;
                    }

                    node = &node.kids[i];
                },
            }
        }

        for x in walk(way) {
            yield x;
        }
    }

    pub fn keys(&self) -> impl Iter<&K> {
        for (key, _) in self.iter() {
            yield key;
        }
    }

    pub fn values(&self) -> impl Iter<&V> {
        for (_, value) in self.iter() {
            yield value;
        }
    }
}

// Gives the entries from the place that `way` ends at.
fn walk<K, V>(way: Vec<(&Node<K, V>, usize)>) -> impl Iter<(&K, &V)> {
    let mut way = way;

    while let Some((node, i)) = way.pop() {
        if i >= node.pairs.len() {
            continue;
        }

        let pair = &node.pairs[i];

        way.push((node, i + 1));

        if !node.kids.empty() {
            let mut below = &node.kids[i + 1];

            loop {
                way.push((below, 0usize));

                if below.kids.empty() {
                    break;
                }

                below = &below.kids[0];
            }
        }

        yield (&pair.0, &pair.1);
    }
}

impl Clone for Node<K, V> {
    fn clone(&self) -> Self {
        let mut pairs = Vec::with(self.pairs.len());

        for (key, value) in &self.pairs {
            pairs.push((K::clone(key), V::clone(value)));
        }

        Self { pairs, kids: self.kids.clone() }
    }
}

impl Clone for Tree<K, V> {
    fn clone(&self) -> Self {
        Self { root: self.root.clone(), len: self.len }
    }
}

impl Default for Tree<K, V> {
    fn default() -> Self {
        Self::new()
    }
}

impl Debug for Tree<K, V> {
    fn debug<W: Write>(&self, to: &mut W) {
        let mut before = "{";

        for (key, value) in self.iter() {
            to.write(before);
            key.debug(to);
            to.write(": ");
            value.debug(to);
            before = ", ";
        }

        to.write(if self.len == 0 { "{}" } else { "}" });
    }
}
