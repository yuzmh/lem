// Other programs.

use alloc::{Str, Vec};
use sys::{host, Error};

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
    join: Option<fn(&[(Str, Str)]) -> Result<host::Block, Error>>,
    feed: Option<fn(&[u8]) -> Result<host::Feed, Error>>,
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
        all.join = Some(host::joined);
        all
    }

    // What it reads, in place of the input of this program.
    pub fn input(self, bytes: &[u8]) -> Self {
        let mut all = self;

        all.input.clear();
        all.input.extend(bytes);
        all.feed = Some(host::fed);
        all
    }

    fn spawn(&self, capture: bool) -> Result<(host::Process, Option<i32>), Error> {
        let block = match self.join {
            Some(join) => Some(join(&self.vars)?),
            None => None,
        };
        let feed = match self.feed {
            Some(feed) => Some(feed(&self.input)?),
            None => None,
        };

        host::spawn(&self.words, &self.dir, block, feed, capture)
    }

    // Starts it, and does not wait.
    pub fn start(&self) -> Result<Child, Error> {
        let (process, _) = self.spawn(false)?;

        Ok(Child { process })
    }

    // Runs it until it ends, and returns its code.
    pub fn run(&self) -> Result<i32, Error> {
        self.start()?.wait()
    }

    // Runs it, and keeps what it writes to its output.
    pub fn output(&self) -> Result<Output, Error> {
        let (mut process, from) = self.spawn(true)?;
        let bytes = drained(from.get());

        Ok(Output { code: process.wait()?, bytes: bytes? })
    }
}

// All bytes of a file until its end, which is closed then.
fn drained(file: i32) -> Result<Vec<u8>, Error> {
    let mut all = Vec::new();
    let mut part = [0u8; 16384];

    let result = loop {
        match host::read(file, &mut part) {
            Ok(0) => break Ok(()),
            Ok(n) => all.extend(&part[..n]),
            Err(why) => break Err(why),
        }
    };

    host::shut(file);
    result?;
    Ok(all)
}

// A program that was started. When it is dropped, it goes on, and leaves nothing behind when it
// ends.
pub struct Child {
    process: host::Process,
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
