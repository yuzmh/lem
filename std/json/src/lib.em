// The cask `json`: texts in JSON as values, and values as such texts.

use alloc::{Str, Vec};
use core::{fmt::Write, form::digits};
use read::Reader;

pub use read::Error;

#[bare]
#[derive(Clone, Equal)]
pub enum Json {
    Null,
    Bool(bool),
    Number(f64),
    Text(Str),
    List(Vec<Json>),
    // In the order of the text.
    Object(Vec<(Str, Json)>),
}

impl Json {
    // The value that a text has.
    pub fn read(text: &str) -> Result<Json, Error> {
        let mut from = Reader::new(text.bytes());
        let all = from.value(0)?;

        from.end()?;
        Ok(all)
    }

    // The value of a name in an object. The last one counts, if there are several.
    pub fn get(&self, name: &str) -> Option<&Json> {
        let mut found = None;

        if let Object(all) = self {
            for (key, value) in all {
                if &**key == name {
                    found = Some(value);
                }
            }
        }

        found
    }

    // An element of a list.
    pub fn at(&self, i: usize) -> Option<&Json> {
        match self {
            List(all) => all.get(i),
            _ => None,
        }
    }

    pub fn number(&self) -> Option<f64> {
        match self {
            Number(x) => Some(*x),
            _ => None,
        }
    }

    pub fn text(&self) -> Option<&str> {
        match self {
            Text(x) => Some(&**x),
            _ => None,
        }
    }

    pub fn bool(&self) -> Option<bool> {
        match self {
            Bool(x) => Some(*x),
            _ => None,
        }
    }

    pub fn list(&self) -> Option<&[Json]> {
        match self {
            List(x) => Some(&**x),
            _ => None,
        }
    }
}

// Writes a text with its quotes.
fn quoted<W: Write>(text: &str, to: &mut W) {
    let mut from = 0usize;

    to.write("\"");

    for (at, c) in text.indices() {
        if c >= 32 && c != '"' && c != '\\' {
            continue;
        }

        to.write(text.sub(from, at));
        from = at + 1;

        match c {
            '"' => to.write("\\\""),
            '\\' => to.write("\\\\"),
            '\n' => to.write("\\n"),
            '\t' => to.write("\\t"),
            '\r' => to.write("\\r"),
            _ => write!(to, "\\u", digits(c, 16, 4)),
        }
    }

    to.write(text.sub(from, text.len()));
    to.write("\"");
}

// The shortest text in JSON. A number that JSON has no word for is `null`.
impl Debug for Json {
    fn debug<W: Write>(&self, to: &mut W) {
        match self {
            Null => to.write("null"),
            Bool(x) => x.debug(to),
            Number(x) => if x.finite() { x.debug(to) } else { to.write("null") },
            Text(x) => quoted(x, to),
            List(all) => {
                to.write("[");

                for i in 0..all.len() {
                    if i > 0 {
                        to.write(",");
                    }

                    all[i].debug(to);
                }

                to.write("]");
            },
            Object(all) => {
                to.write("{");

                for i in 0..all.len() {
                    if i > 0 {
                        to.write(",");
                    }

                    quoted(&all[i].0, to);
                    to.write(":");
                    all[i].1.debug(to);
                }

                to.write("}");
            },
        }
    }
}
