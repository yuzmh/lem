"""project.py - Tests the command `lem` on projects: modules, casks and the cache.

Part of the LEM project, under the MIT License.
SPDX-License-Identifier: MIT

    project.py LEM
"""

import os
import shutil
import subprocess
import sys
import tempfile

lem = os.path.abspath(sys.argv[1])
os.environ.setdefault("ASAN_OPTIONS", "detect_leaks=0:use_sigaltstack=0")
folder = tempfile.TemporaryDirectory()
os.chdir(folder.name)


def write(path, text):
    os.makedirs(os.path.dirname(path) or ".", exist_ok=True)

    with open(path, "w", encoding="utf-8") as file:
        file.write(text)


def run(where, *args, code=0):
    """Run lem in the folder WHERE, and return what it writes."""
    done = subprocess.run(
        [lem, *args], cwd=where, capture_output=True, text=True, timeout=60
    )
    out = done.stdout + done.stderr
    assert done.returncode == code, f"{args}: {done.returncode}, not {code}\n{out}"

    return out


# A new project works at once.
run(".", "new", "first")
run("first", "run")
run("first", "test")
run("first", "check")

# Modules, privacy, and a cask of its own.
write("maths/cask.lem", "name = maths\nversion = 0.1.0\n")
write("maths/src/lib.em", "pub fn one() -> i32 { 1 }\nfn hidden() {}\n")
write("maths/src/area.em", "pub fn of(w: i32, h: i32) -> i32 { w * h }\n")
write("app/cask.lem", "name = app\n[depend]\nmaths = ../maths  # near\n")
main = """use maths::area;
use tools::twice;

fn main() -> i32 { area::of(3, 2) + maths::one() + twice(%d) }
"""
write("app/src/main.em", main % 4)
write("app/src/tools.em", "pub fn twice(x: i32) -> i32 { x * 2 }\nfn own() {}\n")
run("app", "run", code=15)
run("app", "run", "-o:fast", code=15)

# Changes are seen, wherever they are.
write("app/src/main.em", main % 5)
run("app", "run", code=17)
write("maths/src/area.em", "pub fn of(w: i32, h: i32) -> i32 { w * h + 1 }\n")
run("app", "run", code=18)
run("app", "run", "-o:fast", code=18)
write("app/src/tools.em", "pub fn twice(x: i32) -> i32 { x * 3 }\nfn own() {}\n")
run("app", "run", code=23)
run("app", "run", code=23)

# The same text again gives the same bytes, also without the cache.
run("app", "build", "-p", "a")
run("app", "clean")
run("app", "build", "-p", "b")
a, b = (open(f"app/{x}", "rb").read() for x in "ab")
assert a == b, "two builds differ"

# Nobody sees what is private.
write("app/src/main.em", "fn main() { tools::own(); }\n")
assert "own" in run("app", "check", code=1)
write("app/src/main.em", "fn main() { maths::hidden(); }\n")
assert "hidden" in run("app", "check", code=1)
write("app/src/main.em", "use nowhere::x;\nfn main() {}\n")
assert "nowhere" in run("app", "check", code=1)

# What the manifest forbids is forbidden in all files.
write("app/cask.lem", "name = app\nforbid = mem\n")
write("app/src/main.em", "#![enable(mem)]\nfn main() {}\n")
assert "forbidden" in run("app", "check", code=1)

# Mistakes in the file of a cask.
for text, what in {
    "name = app\nnam = x\n": "no key `nam`",
    "name = 1x\n": "small letters",
    "version = 1\n": "needs a `name`",
    "name = app\n[what]\n": "no section",
    "name = app\nenable = f17\n": "no feature",
    "name = app\n[fast]\nlto = much\n": "thin",
    "name = app\nprofile\n": "key = value",
}.items():
    write("app/cask.lem", text)
    assert what in run("app", "check", code=1), text

# A cask from Git, with a lock.
if shutil.which("git"):
    git = ["git", "-c", "user.name=t", "-c", "user.email=t@t", "-C", "json"]
    write("json/cask.lem", "name = json\nversion = 1.0.0\n")
    write("json/src/lib.em", "pub fn value() -> i32 { 1 }\n")

    def commit(*tag):
        subprocess.run([*git, "add", "-A"], check=True)
        subprocess.run([*git, "commit", "-qm", "x"], check=True)

        if tag:
            subprocess.run([*git, "tag", *tag], check=True)

    subprocess.run([*git, "init", "-qb", "main"], check=True)
    commit("v1")
    address = "file://" + os.path.abspath("json")
    write("app/cask.lem", f"name = app\n[depend]\njson = {address} main\n")
    write("app/src/main.em", "fn main() -> i32 { json::value() }\n")
    run("app", "run", code=1)
    lock = open("app/cask.lock").read()
    write("json/src/lib.em", "pub fn value() -> i32 { 2 }\n")
    commit()
    run("app", "clean")
    run("app", "run", code=1)
    assert lock == open("app/cask.lock").read(), "the lock has changed"
    run("app", "update")
    run("app", "run", code=2)
    write("app/cask.lem", f"name = app\n[depend]\njson = {address} v1\n")
    run("app", "run", code=1)
    assert "json 1.0.0" in run("app", "tree")
    write("app/cask.lem", f"name = app\n[depend]\njson = {address} v9\n")
    assert "cannot get" in run("app", "check", code=1)

# Tests in a folder of their own.
run(".", "new", "both", "-l")
out = run("both", "test")
assert "test/all::doubles" in out and "2 passed" in out, out

# Wrong uses of the command.
run(".", "nothing", code=1)
run(".", "build", "--release", code=1)
print("all good")

# Debuggers get lines, variables and types.
write(
    "seen/src/main.em",
    """enum Shape { Dot, Box { w: u8, name: &str } }

#[noinline]
fn show(s: Shape, all: &[u32], i: usize) -> u32 {
    let first = all[0];

    first + all[i]
}

fn main() { show(Shape::Box { w: 3, name: "abc" }, &[7, 8], when_()); }
fn when_() -> usize { 5 }
""",
)
write("seen/cask.lem", "name = seen\n")
run("seen", "build", "-g", "-o:none")
done = subprocess.run(["seen/out/none/seen"], capture_output=True, text=True)
assert "the index is 5, and the length 2" in done.stderr, done.stderr
assert "main.em:7:" in done.stderr, done.stderr

if shutil.which("gdb"):
    commands = ["set debuginfod enabled off", "run", "up 4", "info locals", "info args"]
    out = subprocess.run(
        ["gdb", "-batch", *sum((["-ex", x] for x in commands), []), "seen/out/none/seen"],
        capture_output=True,
        text=True,
        timeout=60,
    ).stdout
    assert "main.em:7" in out and "first = 7" in out, out
    assert 'w: 3, name: "abc"' in out and "[7, 8]" in out, out

# A program without `core`, which has what it needs itself.
write(
    "alone/src/main.em",
    """#[op("+")]
#[open]
trait Plus { fn plus(self, other: Self) -> Self; }

#[copy]
trait Plain {}

#[bare]
#[gen]
#[try]
enum Maybe<T> { Yes(T), No }

#[derive(Plain)]
struct Pair { a: i32, b: i32 }

impl Plus for Pair { fn plus(self, o: Pair) -> Pair { Pair { a: self.a + o.a, b: self.b + o.b } } }

fn two() -> gen<i32> { yield 1; yield 2; }

extern "C" { fn exit(code: i32) -> never; }

#[panic]
fn halt(text: &str) -> never { #[unsafe(ffi)] exit(text.len() as i32 % 100 + 100) }

fn half(n: i32) -> Maybe<i32> { if n % 2 == 0 { Yes(n / 2) } else { No } }
fn both(n: i32) -> Maybe<i32> { let x = half(n)?; Yes(x + 1) }

fn main() -> i32 {
    let p = Pair { a: 1, b: 2 };
    let mut sum = (p + p).b;

    for x in two() { sum += x; }

    match both(8) { Yes(x) => { sum += x; } No => {} }

    assert!(sum != 12);
    sum
}
""",
)
write("alone/cask.lem", "name = alone\n[depend]\ncore = none\n")
assert "warning" not in run("alone", "run", code=139)  # 100, and the length of the text
write("alone/src/more.em", "fn f(a: u8, b: u8) -> bool { a <=> b; true }\n")
assert "nothing is there for `<=>`" in run("alone", "check", code=1)
os.remove("alone/src/more.em")

# Another `core`, and one from the net.
std = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "std")
shutil.copytree(os.path.join(std, "core", "src"), "mine/src")
write("mine/cask.lem", "name = core\nenable = f16 f80 f128\n")

with open("mine/src/mem.em", "a") as f:
    f.write("pub fn special() -> i32 { 42 }\n")

write("own/cask.lem", "name = own\n[depend]\ncore = ../mine\n")
write("own/src/main.em", "fn main() -> i32 { core::mem::special() }\n")
run("own", "run", code=42)

if shutil.which("git"):
    shutil.copytree(os.path.join(std, "core", "src"), "net/std/core/src")
    write("net/std/core/cask.lem", "name = core\nenable = f16 f80 f128\n")
    git[git.index("json")] = "net"
    subprocess.run([*git, "init", "-qb", "main"], check=True)
    commit("v0.2.0")
    os.environ["LEM_STD"] = "file://" + os.path.abspath("net")
    os.environ["LEM_HOME"] = os.path.abspath("home")
    write("far/cask.lem", "name = far\n")
    write("far/src/main.em", "fn main() -> i32 { Some(7).get() }\n")
    run("far", "run", code=7)
    assert os.path.exists("home/0.2.0/core/cask.lem")
    shutil.rmtree("net")
    write("far/src/main.em", "fn main() -> i32 { Some(8).get() }\n")
    run("far", "run", code=8)
    del os.environ["LEM_STD"], os.environ["LEM_HOME"]

# The tests of `core` itself.
shutil.copytree(os.path.join(std, "core"), "core", ignore=shutil.ignore_patterns(".lem", "out"))
run("core", "check")
run("core", "test")
