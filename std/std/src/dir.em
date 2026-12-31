// Folders, with all that is in them.

use alloc::{Str, Vec};
use sys::{host::file as host, Error};

pub use sys::Kind;

// What `walk` finds.
pub struct Entry {
    pub path: Str,
    pub kind: Kind,
}

// Makes a folder, and all above it that are not there. One that is there already is fine.
pub fn make(path: &str) -> Result<(), Error> {
    for i in 1..path.len() {
        if path::issep(path.bytes()[i]) && !path::issep(path.bytes()[i - 1]) {
            // Those that are there fail, and what is wrong shows at the end.
            let _ = host::make(path.sub(0, i), false);
        }
    }

    match host::make(path, false) {
        Err(why) if why == Error::EXISTS && host::stat(path, true)?.kind == Kind::Folder => Ok(()),
        other => other,
    }
}

// Removes a folder with all in it, or a file. Links are removed, and what they lead to stays.
pub fn remove(path: &str) -> Result<(), Error> {
    gone(path, host::stat(path, false)?.kind)
}

fn gone(path: &str, kind: Kind) -> Result<(), Error> {
    if kind == Kind::Folder {
        for (name, kind) in &entries(path)? {
            gone(&path::join(path, name), *kind)?;
        }
    }

    host::remove(path)
}

// The names in a folder with what they are.
fn entries(path: &str) -> Result<Vec<(Str, Kind)>, Error> {
    let mut folder = host::opened(path)?;
    let mut all = Vec::new();

    while let Some(entry) = folder.next()? {
        all.push(entry);
    }

    all.sort_by(|a, b| *a.0 < *b.0);
    Ok(all)
}

// The names of all that is in a folder, in the order of their bytes.
pub fn list(path: &str) -> Result<Vec<Str>, Error> {
    let mut names = Vec::new();

    for (name, _) in entries(path)?.each() {
        names.push(name);
    }

    Ok(names)
}

// All in a folder, also what is in the folders in it: each folder before its content, and the
// names of one folder in order. Links are given, and not followed. What cannot be read gives an
// error, and the walk goes on.
pub fn walk(path: &str) -> impl Iter<Result<Entry, Error>> {
    // What is still to give, the next one last.
    let mut left = Vec::new();

    if let Err(why) = push(path, &mut left) {
        yield Err(why);
    }

    while let Some(entry) = left.pop() {
        let mut wrong = None;

        if entry.kind == Kind::Folder {
            wrong = push(&entry.path, &mut left).error();
        }

        yield Ok(entry);

        if let Some(why) = wrong {
            yield Err(why);
        }
    }
}

fn push(path: &str, left: &mut Vec<Entry>) -> Result<(), Error> {
    let mut all = entries(path)?;

    all.rev();

    for (name, kind) in all.each() {
        left.push(Entry { path: path::join(path, &name), kind });
    }

    Ok(())
}

// The current folder, from the root.
pub fn here() -> Result<Str, Error> {
    host::here()
}

// Makes a folder the current one. This counts for all of the program.
pub fn go(path: &str) -> Result<(), Error> {
    host::go(path)
}

// A new empty folder that only its owner can use, which is removed with all in it at its end.
pub struct Temp {
    path: Str,
}

impl Deref for Temp {
    fn deref(&self) -> &str {
        &self.path
    }
}

impl Drop for Temp {
    fn drop(&mut self) {
        let _ = remove(&self.path);
    }
}

pub fn temp() -> Result<Temp, Error> {
    Ok(Temp { path: sys::unused(|path| host::make(path, true))? })
}
