# JSON

On this page: reading and writing JSON with the cask `json`.

`Json::read` makes a value of a text. An [error](../tour/errors.md) says at which byte the text is
wrong.

```rust
use json::Json;

#[test]
fn reading() {
    let x = Json::read("{\"name\": \"lem\", \"sizes\": [1, 2.5]}").get();

    same!(x.get("name").get().text(), Some("lem"));
    same!(x.get("sizes").get().at(1).get().number(), Some(2.5));
    same!(Json::read("[1,]").error().get().at, 3);
}
```

`Json` is an enum, so [`match`](../tour/match.md) works on it:

| Variant       | Holds                                          | Function          |
| ------------- | ---------------------------------------------- | ----------------- |
| `Null`        | nothing                                        |                   |
| `Bool(x)`     | a `bool`                                       | `bool()`          |
| `Number(x)`   | an `f64`, so integers are exact up to 2^53     | `number()`        |
| `Text(x)`     | a [`Str`](str.md)                              | `text()`          |
| `List(all)`   | a `Vec<Json>`                                  | `list()`, `at(i)` |
| `Object(all)` | a `Vec<(Str, Json)>`, in the order of the text | `get(name)`       |

Each function returns `None` if the value is of another kind.

Printing a `Json` writes it as JSON:

```rust
use alloc::{format, vec, Str};
use json::Json;

#[test]
fn writing() {
    let list = Json::List(vec!(Json::Null, Json::Bool(true), Json::Number(1.5)));
    let all = Json::Object(vec!((Str::from("a"), list)));

    same!(&*format!(all), "{\"a\":[null,true,1.5]}");
}
```

Lists can stand in one another up to 200 deep. More is an error, so that no text can use up the
stack.

Next: [math](math.md).
