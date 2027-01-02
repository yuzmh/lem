# CSV

`std::csv::read` reads a text into rows of fields. Each field is a `Str`. A row ends with
LF or CRLF, and the last row can end with the text. A quoted field can contain commas and
line breaks. Two quotes inside it stand for one quote.

```rust
use std::csv;

#[test]
fn fields() {
    let line = csv::row(&["lime", "red, green", ""]);
    let rows = csv::read(&line).get();

    same!(rows[0][1], "red, green");
    same!(rows[0][2], "");
}
```

`row` quotes every field and ends the row with CRLF. `read` accepts rows of different lengths.
On a misplaced or missing quote it returns the byte offset where it found the error.
