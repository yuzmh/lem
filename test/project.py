"""project.py - Tests the command `lem` on projects: modules, packages and the cache.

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

# Modules, privacy, and a package of its own.
write("maths/package.lem", "name = maths\nversion = 0.1.0\n")
write("maths/src/lib.em", "pub fn one() -> i32 { 1 }\nfn hidden() {}\n")
write("maths/src/area.em", "pub fn of(w: i32, h: i32) -> i32 { w * h }\n")
write("app/package.lem", "name = app\n[depend]\nmaths = ../maths  # near\n")
main = """use maths::area;
use tools::twice;

fn main() -> i32 { area::of(3, 2) + maths::one() + twice(%d) }
"""
write("app/src/main.em", main % 4)
write("app/src/tools.em", "pub fn twice(x: i32) -> i32 { x * 2 }\nfn own() {}\n")
run("app", "run", code=15)
run("app", "run", "-o:speed", code=15)

# Changes are seen, wherever they are.
write("app/src/main.em", main % 5)
run("app", "run", code=17)
write("maths/src/area.em", "pub fn of(w: i32, h: i32) -> i32 { w * h + 1 }\n")
run("app", "run", code=18)
run("app", "run", "-o:speed", code=18)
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
write("app/package.lem", "name = app\nforbid = mem\n")
write("app/src/main.em", "#![enable(mem)]\nfn main() {}\n")
assert "forbidden" in run("app", "check", code=1)

# Mistakes in the file of a package.
for text, what in {
    "name = app\nnam = x\n": "no key `nam`",
    "name = 1x\n": "small letters",
    "version = 1\n": "needs a `name`",
    "name = app\n[what]\n": "no section",
    "name = app\nenable = f17\n": "no feature",
    "name = app\n[speed]\nlto = much\n": "thin",
    "name = app\nprofile\n": "key = value",
}.items():
    write("app/package.lem", text)
    assert what in run("app", "check", code=1), text

# A package from Git, with a lock.
if shutil.which("git"):
    git = ["git", "-c", "user.name=t", "-c", "user.email=t@t", "-C", "json"]
    write("json/package.lem", "name = json\nversion = 1.0.0\n")
    write("json/src/lib.em", "pub fn value() -> i32 { 1 }\n")

    def commit(*tag):
        subprocess.run([*git, "add", "-A"], check=True)
        subprocess.run([*git, "commit", "-qm", "x"], check=True)

        if tag:
            subprocess.run([*git, "tag", *tag], check=True)

    subprocess.run([*git, "init", "-qb", "main"], check=True)
    commit("v1")
    address = "file://" + os.path.abspath("json")
    write("app/package.lem", f"name = app\n[depend]\njson = {address} main\n")
    write("app/src/main.em", "fn main() -> i32 { json::value() }\n")
    run("app", "run", code=1)
    lock = open("app/package.lock").read()
    write("json/src/lib.em", "pub fn value() -> i32 { 2 }\n")
    commit()
    run("app", "clean")
    run("app", "run", code=1)
    assert lock == open("app/package.lock").read(), "the lock has changed"
    run("app", "update")
    run("app", "run", code=2)
    write("app/package.lem", f"name = app\n[depend]\njson = {address} v1\n")
    run("app", "run", code=1)
    assert "json 1.0.0" in run("app", "tree")
    write("app/package.lem", f"name = app\n[depend]\njson = {address} v9\n")
    assert "cannot get" in run("app", "check", code=1)

# Wrong uses of the command.
run(".", "nothing", code=1)
run(".", "build", "--release", code=1)
print("all good")
