"""project.py - Tests the command `lem` on projects: modules, packages and the cache.

Part of the LEM project, under the MIT License.
SPDX-License-Identifier: MIT

    project.py LEM
"""

import os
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
write("maths/lem.em", '#![package("maths", "0.1.0")]\n')
write("maths/src/lib.em", "pub fn one() -> i32 { 1 }\nfn hidden() {}\n")
write("maths/src/area.em", "pub fn of(w: i32, h: i32) -> i32 { w * h }\n")
write("app/lem.em", '#![package("app", "0.1.0")]\n#![depend(maths = "../maths")]\n')
main = """use maths::area;
use tools::twice;

fn main() -> i32 { area::of(3, 2) + maths::one() + twice(%d) }
"""
write("app/src/main.em", main % 4)
write("app/src/tools.em", "pub fn twice(x: i32) -> i32 { x * 2 }\nfn own() {}\n")
run("app", "run", code=15)
run("app", "run", "-r", code=15)

# Changes are seen, wherever they are.
write("app/src/main.em", main % 5)
run("app", "run", code=17)
write("maths/src/area.em", "pub fn of(w: i32, h: i32) -> i32 { w * h + 1 }\n")
run("app", "run", code=18)
run("app", "run", "-r", code=18)
write("app/src/tools.em", "pub fn twice(x: i32) -> i32 { x * 3 }\nfn own() {}\n")
run("app", "run", code=23)
run("app", "run", code=23)

# The same text again gives the same bytes, also without the cache.
run("app", "build", "-o", "a")
run("app", "clean")
run("app", "build", "-o", "b")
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
write("app/lem.em", '#![package("app", "0.1.0")]\n#![forbid(mem)]\n')
write("app/src/main.em", "#![enable(mem)]\nfn main() {}\n")
assert "forbidden" in run("app", "check", code=1)

# Wrong uses of the command.
run(".", "nothing", code=1)
run(".", "build", "--release", code=1)
print("all good")
