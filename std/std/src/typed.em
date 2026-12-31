// What is typed. It is in the cask itself, as `print` is.

use alloc::Str;
use file::File;
use sys::Error;

// The next line of the input without its end, or `None` behind the last one. What was printed is
// sent first, so that a question is there before the answer.
pub fn input() -> Result<Option<Str>, Error> {
    flush();
    Ok(File::input().line()?.map(Str::from))
}
