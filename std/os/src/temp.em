// New files and folders in the folder for those that do not stay.

use alloc::{fmt, Str};

// A path there, where `make` has made something that was not there.
pub fn unused<F: fn(&str) -> Result<(), Error>>(make: F) -> Result<Str, Error> {
    let mut n = time::now();

    for i in 0..100 {
        let dir = file::temp_dir();
        let sep = if dir.ends(file::SEP) || dir.ends("/") { "" } else { file::SEP };
        let path = fmt!(&*dir, sep, "lem-", n);

        match make(&path) {
            Ok(_) => return Ok(path),
            Err(why) if why == Error::EXISTS => n = n *% 6364136223846793005 +% 1,
            Err(why) => return Err(why),
        }
    }

    Err(Error::EXISTS)
}

// A new empty file that only its owner can read.
pub fn new_file() -> Result<Str, Error> {
    unused(|path| {
        file::close(file::open(path, file::How::New)?);
        Ok(())
    })
}

// A new empty folder that only its owner can use.
pub fn new_folder() -> Result<Str, Error> {
    unused(|path| file::make_dir(path, true))
}
