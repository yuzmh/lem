// What is known of files, and how they are opened.

// The nanoseconds of a second, the unit of all times.
pub const SEC: u64 = 1000000000;

// What a path leads to. `Other` is a device, a pipe or a socket.
#[derive(Clone, Copy, Equal, Debug)]
pub enum Kind {
    File,
    Folder,
    Link,
    Other,
}

// What the system knows of a file or a folder. Times are nanoseconds since 1970.
#[derive(Clone, Copy)]
pub struct Info {
    pub size: u64,
    pub modified: u64,
    pub accessed: u64,
    pub kind: Kind,
    pub writable: bool,
    // Only systems like Unix have these: the permissions, and where the file is. Windows has 0.
    pub mode: u32,
    pub dev: u64,
    pub ino: u64,
}

// What a file is opened for: to read, to write anew or behind what is there, or to make one that
// was not there, which only its owner can read.
#[derive(Clone, Copy, Equal)]
pub enum How {
    Read,
    Create,
    Append,
    New,
}
