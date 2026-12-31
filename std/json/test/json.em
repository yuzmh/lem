use alloc::format;
use json::{Error, Json};

fn again(text: &str, want: &str) {
    same!(&*format!(Json::read(text).get()), want);
}

fn wrong(text: &str, at: usize) {
    same!(Json::read(text).error(), Some(Error { at }));
}

#[test]
fn values() {
    again(" { \"a\" : [ 1 , -2.5e3, true, null ] ,\n\"b\":{}, \"c\":[]} ", "{\"a\":[1,-2500,true,null],\"b\":{},\"c\":[]}");
    again("\"\\u00e9\\ud83c\\udf4b \\\"\\\\\\/\\n\\u0001\"", "\"é🍋 \\\"\\\\/\\n\\u0001\"");
    again("0", "0");
}

#[test]
fn parts() {
    let x = Json::read("{\"name\":\"lem\",\"size\":[1,2],\"name\":\"last\",\"ok\":true}").get();

    same!(x.get("name").get().text(), Some("last"));
    same!(x.get("size").get().at(1).get().number(), Some(2.0));
    same!(x.get("size").get().list().get().len(), 2);
    same!(x.get("ok").get().bool(), Some(true));
    assert!(x.get("none").none() && x.at(0).none() && x.number().none());
}

#[test]
fn mistakes() {
    wrong("", 0);
    wrong("[1,]", 3);
    wrong("[1 2]", 3);
    wrong("01", 1);
    wrong("1.", 2);
    wrong("-", 1);
    wrong("tru", 0);
    wrong("\"a", 2);
    wrong("\"\n\"", 1);
    wrong("\"\\x\"", 2);
    wrong("\"\\ud800\"", 7);
    wrong("{1:2}", 1);
    wrong("{\"a\" 1}", 5);
    wrong("null x", 5);
}

#[test]
fn deep() {
    let mut text = alloc::Str::new();

    for _ in 0..100000 {
        text += "[";
    }

    assert!(Json::read(&text).err());
}
