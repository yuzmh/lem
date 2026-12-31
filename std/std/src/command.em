// Other programs, which all systems but WASI have.

#![when(os != "wasi")]

use alloc::{Str, Vec};
use os::{file, proc as native, Error};

// What a program left: its code, and what it wrote to its output.
pub struct Output {
    pub code: i32,
    pub bytes: Vec<u8>,
}

// A program to run, with its arguments and what it gets.
pub struct Command {
    // The name first.
    words: Vec<Str>,
    dir: Str,
    vars: Vec<(Str, Str)>,
    input: Vec<u8>,
    // `env` and `input` set these, so that a program without them does not carry their code.
    join: Option<fn(&[(Str, Str)]) -> Result<native::Block, Error>>,
    feed: Option<fn(&[u8]) -> Result<native::Feed, Error>>,
}

impl Command {
    // The program `name`, which is looked for in the folders of `PATH`.
    pub fn new(name: &str) -> Self {
        let words = Vec::of([Str::from(name)]);

        Self {
            words,
            dir: Str::new(),
            vars: Vec::new(),
            input: Vec::new(),
            join: None,
            feed: None,
        }
    }

    // Adds one argument. No shell reads it, so nothing in it has a meaning.
    pub fn arg(self, word: &str) -> Self {
        let mut all = self;

        all.words.push(Str::from(word));
        all
    }

    // The folder that it runs in.
    pub fn dir(self, path: &str) -> Self {
        let mut all = self;

        all.dir = Str::from(path);
        all
    }

    // A variable of its environment, which else is that of this program.
    pub fn env(self, name: &str, value: &str) -> Self {
        let mut all = self;

        all.vars.push((Str::from(name), Str::from(value)));
        all.join = Some(native::joined);
        all
    }

    // What it reads, in place of the input of this program.
    pub fn input(self, bytes: &[u8]) -> Self {
        let mut all = self;

        all.input.clear();
        all.input.extend(bytes);
        all.feed = Some(native::fed);
        all
    }

    fn own_feed(&self) -> Result<Option<native::Feed>, Error> {
        match self.feed {
            Some(feed) => Ok(Some(feed(&self.input)?)),
            None => Ok(None),
        }
    }

    fn spawn(
        &self,
        feed: Option<native::Feed>,
        capture: bool,
    ) -> Result<(native::Process, Option<i32>), Error> {
        let block = match self.join {
            Some(join) => Some(join(&self.vars)?),
            None => None,
        };

        native::spawn(&self.words, &self.dir, block, feed, capture)
    }

    // Starts it, and does not wait.
    pub fn start(&self) -> Result<Child, Error> {
        let (process, _) = self.spawn(self.own_feed()?, false)?;

        Ok(Child { process })
    }

    // Runs it until it ends, and returns its code.
    pub fn run(&self) -> Result<i32, Error> {
        self.start()?.wait()
    }

    // Runs it, and keeps what it writes to its output.
    pub fn output(&self) -> Result<Output, Error> {
        let (mut process, from) = self.spawn(self.own_feed()?, true)?;
        let bytes = drained(from.get());

        Ok(Output { code: process.wait()?, bytes: bytes? })
    }
}

// All bytes of a file until its end, which is closed then.
fn drained(from: i32) -> Result<Vec<u8>, Error> {
    let mut all = Vec::new();
    let result = file::drain(from, &mut all);

    file::close(from);
    result.map(|_| all)
}

// Runs the programs side by side, each reading what the one before writes, as `a | b` in a shell.
// The first one reads its `input`, and the others' are not read. It returns what the last one
// wrote and its code.
#[pre(all.len() > 0)]
pub fn pipeline(all: &[Command]) -> Result<Output, Error> {
    let mut before = Vec::new();
    let mut feed = all[0].own_feed()?;

    for i in 0..all.len() - 1 {
        let (process, from) = all[i].spawn(feed, true)?;

        before.push(process);
        feed = Some(native::piped_from(from.get()));
    }

    let (mut process, from) = all[all.len() - 1].spawn(feed, true)?;
    let bytes = drained(from.get());

    for mut x in before.each() {
        x.wait()?;
    }

    Ok(Output { code: process.wait()?, bytes: bytes? })
}

// A program that was started. When it is dropped, it goes on, and leaves nothing behind when it
// ends.
pub struct Child {
    process: native::Process,
}

impl Child {
    // The number that the system has for it.
    pub fn id(&self) -> u32 {
        self.process.id()
    }

    // Waits for it, and returns its code.
    pub fn wait(self) -> Result<i32, Error> {
        let mut process = self.process;

        process.wait()
    }

    // Ends it at once. Call `wait` to know when it has gone.
    pub fn kill(&mut self) -> Result<(), Error> {
        self.process.kill()
    }
}
