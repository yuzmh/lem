"""project.py - Tests the command `lem` on whole casks.

Part of the LEM project, under the MIT License.
SPDX-License-Identifier: MIT

    project.py LEM         run all cases
    project.py LEM NAME    run one case
"""

import os
import shutil
import subprocess
import sys
import tempfile

lem = os.path.abspath(sys.argv[1])
std = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "std")
cases = {}


def case(function):
    """Make FUNCTION a case, which runs in an empty folder."""
    cases[function.__name__] = function

    return function


def write(path, text):
    os.makedirs(os.path.dirname(path) or ".", exist_ok=True)

    with open(path, "w", encoding="utf-8") as file:
        file.write(text)


def run(where, *args, code=0):
    """Run lem in the folder WHERE, and return what it writes."""
    done = subprocess.run(
        [lem, *args], cwd=where, capture_output=True, text=True, timeout=100
    )
    out = done.stdout + done.stderr
    assert done.returncode == code, f"{args}: {done.returncode}, not {code}\n{out}"

    return out


def git(where, *args):
    subprocess.run(
        ["git", "-C", where, "-c", "user.name=t", "-c", "user.email=t@t", *args], check=True
    )


def commit(where, *tag):
    git(where, "add", "-A")
    git(where, "commit", "-qm", "x")

    if tag:
        git(where, "tag", *tag)


@case
def begin():
    """What `new` makes works at once."""
    for name, flags in (("one", []), ("two", ["-l"])):
        run(".", "new", name, *flags)
        run(name, "check")
        assert "0 failed" in run(name, "test")
        assert "ns" in run(name, "bench")

    run("one", "run")
    assert "test/all::doubles" in run("two", "test")


@case
def modules():
    """Modules, privacy, and a cask beside this one."""
    write("maths/cask.lem", "name = maths\nversion = 0.1.0\n")
    write("maths/src/lib.em", "pub fn one() -> i32 { 1 }\nfn hidden() {}\n")
    write("maths/src/area.em", "pub fn of(w: i32, h: i32) -> i32 { w * h }\n")
    write("app/cask.lem", "name = app\n[depend]\nmaths = ../maths  # near\n")
    write("app/src/tools.em", "pub fn twice(x: i32) -> i32 { x * 2 }\nfn own() {}\n")

    main = """use maths::area;
use tools::twice;

fn main() -> i32 { area::of(3, 2) + maths::one() + twice(%d) }
"""

    write("app/src/main.em", main % 4)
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

    for text, what in {
        "fn main() { tools::own(); }\n": "own",
        "fn main() { maths::hidden(); }\n": "hidden",
        "use nowhere::x;\nfn main() {}\n": "nowhere",
    }.items():
        write("app/src/main.em", text)
        assert what in run("app", "check", code=1)


@case
def same():
    """The same text gives the same bytes, also without the cache."""
    run(".", "new", "app")
    run("app", "build", "-p", "a")
    run("app", "clean")
    run("app", "build", "-p", "b")

    a, b = (open(f"app/{x}", "rb").read() for x in "ab")
    assert a == b


@case
def manifest():
    """Mistakes in `cask.lem`, and what it forbids."""
    write("src/main.em", "#![enable(mem)]\nfn main() {}\n")

    for text, what in {
        "name = app\nforbid = mem\n": "forbidden",
        "name = app\nnam = x\n": "no key `nam`",
        "name = 1x\n": "small letters",
        "version = 1\n": "needs a `name`",
        "name = app\n[what]\n": "no section",
        "name = app\nenable = f17\n": "no feature",
        "name = app\n[fast]\nlto = much\n": "thin",
        "name = app\nprofile\n": "key = value",
    }.items():
        write("cask.lem", text)
        assert what in run(".", "check", code=1), text

    run(".", "nothing", code=1)
    run(".", "build", "--release", code=1)


@case
def lock():
    """A cask from Git stays at its commit until `lem update`."""
    write("json/cask.lem", "name = json\nversion = 1.0.0\n")
    write("json/src/lib.em", "pub fn value() -> i32 { 1 }\n")
    git("json", "init", "-qb", "main")
    commit("json", "v1")

    address = "file://" + os.path.abspath("json")
    write("app/cask.lem", f"name = app\n[depend]\njson = {address} main\n")
    write("app/src/main.em", "fn main() -> i32 { json::value() }\n")
    run("app", "run", code=1)
    before = open("app/cask.lock").read()

    write("json/src/lib.em", "pub fn value() -> i32 { 2 }\n")
    commit("json")
    run("app", "clean")
    run("app", "run", code=1)
    assert before == open("app/cask.lock").read()
    run("app", "update")
    run("app", "run", code=2)

    write("app/cask.lem", f"name = app\n[depend]\njson = {address} v1\n")
    run("app", "run", code=1)
    assert "json 1.0.0" in run("app", "tree")
    write("app/cask.lem", f"name = app\n[depend]\njson = {address} v9\n")
    assert "cannot get" in run("app", "check", code=1)


@case
def debug():
    """Debuggers get lines, variables and types."""
    write("cask.lem", "name = seen\n")
    write(
        "src/main.em",
        """enum Shape { Dot, Box { w: u8, name: &str } }

#[noinline]
fn show(s: Shape, all: &[u32], i: usize) -> u32 {
    let first = all[0];

    first + all[i]
}

fn main() { show(Shape::Box { w: 3, name: "abc" }, &[7, 8], five()); }
fn five() -> usize { 5 }
""",
    )
    run(".", "build", "-g", "-o:none")

    done = subprocess.run(["out/none/seen"], capture_output=True, text=True)
    assert "the index is 5, and the length 2" in done.stderr, done.stderr
    assert "main.em:7:" in done.stderr, done.stderr

    if not shutil.which("gdb"):
        return

    commands = ["set debuginfod enabled off", "run", "up 4", "info locals", "info args"]
    out = subprocess.run(
        ["gdb", "-batch", *sum((["-ex", x] for x in commands), []), "out/none/seen"],
        capture_output=True, text=True, timeout=60,
    ).stdout
    assert "main.em:7" in out and "first = 7" in out, out
    assert 'w: 3, name: "abc"' in out and "[7, 8]" in out, out


@case
def alone():
    """A program without `core` has what the compiler needs itself."""
    write("cask.lem", "name = alone\n[depend]\ncore = none\n")
    write(
        "src/main.em",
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

impl Plus for Pair {
    fn plus(self, o: Pair) -> Pair { Pair { a: self.a + o.a, b: self.b + o.b } }
}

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
    # It ends with 100 and the length of the text.
    assert "warning" not in run(".", "run", code=139)
    write("src/more.em", "fn f(a: u8, b: u8) -> bool { a <=> b; true }\n")
    assert "nothing is there for `<=>`" in run(".", "check", code=1)


@case
def core():
    """Another `core`, and one from the net."""
    shutil.copytree(os.path.join(std, "core", "src"), "mine/src")
    shutil.copy(os.path.join(std, "core", "cask.lem"), "mine")

    with open("mine/src/mem.em", "a", encoding="utf-8") as file:
        file.write("pub fn special() -> i32 { 42 }\n")

    write("own/cask.lem", "name = own\n[depend]\ncore = ../mine\n")
    write("own/src/main.em", "fn main() -> i32 { core::mem::special() }\n")
    run("own", "run", code=42)

    for name in "core", "alloc":
        shutil.copytree(os.path.join(std, name, "src"), f"net/std/{name}/src")
        shutil.copy(os.path.join(std, name, "cask.lem"), f"net/std/{name}")

    version = run(".", "version").split()[1]
    git("net", "init", "-qb", "main")
    commit("net", "v" + version)
    os.environ["LEM_STD"] = "file://" + os.path.abspath("net")
    os.environ["LEM_HOME"] = os.path.abspath("home")
    write("far/cask.lem", "name = far\n")
    write("far/src/main.em", "fn main() -> i32 { Some(7).get() }\n")
    run("far", "run", code=7)
    assert os.path.exists(f"home/{version}/core/cask.lem")

    # Now it is here, and the net is not needed.
    shutil.rmtree("net")
    write("far/src/main.em", "fn main() -> i32 { alloc::Box::new(8).into() }\n")
    run("far", "run", code=8)


@case
def allocator():
    """The program gives all memory itself."""
    write("cask.lem", "name = app\n")
    main = """use alloc::{Bump, Vec};

#[global]
static MEMORY: %s;

fn main() -> i32 {
    let mut v = Vec::<u8>::new();

    v.push(1);
    %s
}
"""
    write("src/main.em", main % ("Bump<4096> = Bump::new()", "(4096 - MEMORY.left()) as i32"))
    run(".", "run", code=4)
    write("src/main.em", main % ("u32 = 1", "0"))
    assert "it gives no memory" in run(".", "check", code=1)


os.environ.setdefault("ASAN_OPTIONS", "detect_leaks=0:use_sigaltstack=0")

for name in sys.argv[2:] or cases:
    if name in ("lock", "core") and not shutil.which("git"):
        continue

    with tempfile.TemporaryDirectory() as folder:
        os.chdir(folder)
        cases[name]()
        os.chdir("/")

    print(f"ok {name}")
