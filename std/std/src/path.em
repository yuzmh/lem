// Paths as texts. `/` comes between names, and on Windows also `\` and drives like `C:`. Nothing
// here asks what there is, except `full`, which needs the current folder.

use alloc::{Str, Vec};
use sys::{host::file as host, Error};

pub fn issep(c: u8) -> bool {
    host::issep(c)
}

// How many bytes name the root: `/`, and on Windows also `C:`, `C:\` or `\\server\share\`.
fn root(path: &str) -> usize {
    let all = path.bytes();
    let n = all.len();

    if host::DRIVES {
        if n >= 2 && all[1] == ':' && all[0].alpha() {
            return if n > 2 && issep(all[2]) { 3 } else { 2 };
        }

        if n >= 2 && issep(all[0]) && issep(all[1]) {
            let mut at = 2usize;

            for part in 0..2 {
                while at < n && !issep(all[at]) {
                    at += 1;
                }

                if at < n {
                    at += 1;
                }
            }

            return at;
        }
    }

    if n > 0 && issep(all[0]) { 1 } else { 0 }
}

// Where the last name begins and ends. Separators behind it do not count.
fn last(path: &str) -> (usize, usize) {
    let low = root(path);
    let mut end = path.len();

    while end > low && issep(path.bytes()[end - 1]) {
        end -= 1;
    }

    let mut start = end;

    while start > low && !issep(path.bytes()[start - 1]) {
        start -= 1;
    }

    (start, end)
}

// `more` in the folder `path`, or `more` itself if it starts at a root.
pub fn join(path: &str, more: &str) -> Str {
    let low = root(more);

    if low > 1 || path.empty() {
        return Str::from(more);
    }

    if low == 1 {
        // On Windows, it stays on the drive or the share.
        let mut end = root(path);

        while end > 0 && issep(path.bytes()[end - 1]) {
            end -= 1;
        }

        let mut all = Str::from(path.sub(0, end));

        all += more;
        return all;
    }

    let mut all = Str::from(path);
    let bare = root(path) == path.len() && path.ends(":");

    if !more.empty() && !issep(path.bytes()[path.len() - 1]) && !bare {
        all += host::SEP;
    }

    all += more;
    all
}

// The last name, or nothing for a root.
pub fn name(path: &str) -> &str {
    let (start, end) = last(path);

    path.sub(start, end)
}

// The name without its ending, such as `a.tar` for `a.tar.gz`.
pub fn stem(path: &str) -> &str {
    let name = name(path);

    name.sub(0, dot(name))
}

// What is behind the last `.` of the name, such as `gz` for `a.tar.gz`, or nothing.
pub fn ext(path: &str) -> &str {
    let name = name(path);
    let at = dot(name);

    name.sub((at + 1).min(name.len()), name.len())
}

// Where the ending begins. A name that begins with `.` has none by that.
fn dot(name: &str) -> usize {
    let mut at = name.len();

    if name == ".." {
        return at;
    }

    while at > 1 {
        at -= 1;

        if name.bytes()[at] == '.' {
            return at;
        }
    }

    name.len()
}

// The path without its last name, or nothing if there is no folder in front.
pub fn parent(path: &str) -> &str {
    let low = root(path);
    let (mut end, _) = last(path);

    if last(path).1 == low {
        return "";
    }

    while end > low && issep(path.bytes()[end - 1]) {
        end -= 1;
    }

    path.sub(0, end)
}

// The path from the root without `.` and `..`, which are read as texts: a link before `..` is
// not followed.
pub fn full(path: &str) -> Result<Str, Error> {
    let all = host::absolute(path)?;
    let low = root(&all);
    let mut names: Vec<&str> = Vec::new();
    let mut start = low;

    for i in low..all.len() + 1 {
        if i < all.len() && !issep(all.bytes()[i]) {
            continue;
        }

        let part = all.sub(start, i);

        start = i + 1;

        if part == ".." {
            names.pop();
        } else if !part.empty() && part != "." {
            names.push(part);
        }
    }

    let mut out = Str::with(all.len());

    for c in all.sub(0, low).chars() {
        out.push(if c < 0x80 && issep(c as u8) { host::SEP.bytes()[0] as u32 } else { c });
    }

    out += &Str::join(&names, host::SEP);
    Ok(out)
}
