// The environment.

#![when(os == "windows")]

use alloc::{Str, Vec};
use windows::error::{done, GetLastError};
use windows::wide::{from_wide, until_zero, wide};

extern "C" {
    fn GetCommandLineW() -> *const u16;
    fn CommandLineToArgvW(line: *const u16, count: *mut i32) -> *const *const u16;
    fn LocalFree(at: *const u8) -> usize;
    fn GetEnvironmentVariableW(name: *const u16, to: *mut u16, room: u32) -> u32;
    fn SetEnvironmentVariableW(name: *const u16, value: *const u16) -> i32;
    fn GetEnvironmentStringsW() -> *const u16;
    fn FreeEnvironmentStringsW(at: *const u16) -> i32;
    fn SetLastError(code: u32);
}

// The words of the command line, which the start of a program of C only has in one code page.
pub fn args() -> Vec<Str> {
    let mut all = Vec::new();
    let mut count = 0i32;

    #[unsafe(mem, ffi)]
    {
        let words = CommandLineToArgvW(GetCommandLineW(), &mut count as *mut i32);

        if words as usize == 0 {
            return all;
        }

        for i in 0..count as usize {
            all.push(from_wide(until_zero(*words.at(i))));
        }

        LocalFree(words as *const u8);
    }

    all
}

pub fn var(name: &str) -> Option<Str> {
    let name = wide(name).value()?;
    let mut to = Vec::repeat(0u16, 256);

    loop {
        #[unsafe(ffi)]
        SetLastError(0);

        let n = #[unsafe(ffi)]
        GetEnvironmentVariableW(&name[0] as *const u16, &mut to[0] as *mut u16, to.len() as u32)
            as usize;

        // `ERROR_ENVVAR_NOT_FOUND`: a variable can also be empty.
        if n == 0 && #[unsafe(ffi)] GetLastError() == 203 {
            return None;
        }

        if n < to.len() {
            return Some(from_wide(&to[..n]));
        }

        to = Vec::repeat(0u16, n + 1);
    }
}

#[unsafe(mem)]
pub fn set(name: &str, value: &str) -> Result<(), Error> {
    if name.empty() || name.bytes().has(&'=') {
        return Err(Error::INVALID);
    }

    let name = wide(name)?;
    let value = wide(value)?;

    done(
        #[unsafe(ffi)]
        SetEnvironmentVariableW(&name[0] as *const u16, &value[0] as *const u16),
    )
}

pub fn vars() -> Vec<(Str, Str)> {
    let mut all = vars_all();

    all.keep(|x| !x.0.empty());
    all
}

// All variables, also the hidden ones with an empty name that hold the folder of each drive.
pub fn vars_all() -> Vec<(Str, Str)> {
    let mut all = Vec::new();

    #[unsafe(mem, ffi)]
    {
        let block = GetEnvironmentStringsW();

        if block as usize == 0 {
            return all;
        }

        let mut at = block;

        while *at != 0 {
            let part = until_zero(at);
            let both = from_wide(part);

            if let Some(i) = both.bytes().find(&'=') {
                all.push((Str::from(both.sub(0, i)), Str::from(both.sub(i + 1, both.len()))));
            }

            at = at.at(part.len() + 1);
        }

        FreeEnvironmentStringsW(block);
    }

    all
}

// Whether the variable is there and not empty.
pub fn marked(name: &str) -> bool {
    var(name).map(|x| !x.empty()).or(false)
}

pub fn home() -> Option<Str> {
    if let Some(home) = var("USERPROFILE") {
        return Some(home);
    }

    let mut home = var("HOMEDRIVE")?;

    home += &var("HOMEPATH")?;
    Some(home)
}
