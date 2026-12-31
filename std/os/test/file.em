use alloc::Vec;
use os::{file, temp, Error};

#[test]
fn files_by_number() {
    let path = temp::new_file().get();
    let at = file::open(&path, file::How::Create).get();

    file::write_all(at, "hello".bytes()).get();
    file::close(at);

    let at = file::open(&path, file::How::Read).get();
    let mut all = Vec::new();

    file::seek(at, 1, 0).get();
    file::drain(at, &mut all).get();
    file::close(at);
    assert!(*all == *"ello".bytes());

    let info = file::info(&path, false).get();

    assert!(info.size == 5 && info.kind == file::Kind::File);
    file::remove(&path).get();
    same!(file::open(&path, file::How::Read).error(), Some(Error::MISSING));
}

#[test]
fn folders() {
    let path = temp::new_folder().get();
    let mut n = 0;
    let mut folder = file::read_dir(&path).get();

    while folder.next().get().some() {
        n += 1;
    }

    same!(n, 0);
    file::remove(&path).get();
}
