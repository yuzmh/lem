"""target.py - Tests programs for other processors and systems.

Part of the LEM project, under the MIT License.
SPDX-License-Identifier: MIT

    target.py LEM objects    make an object file for each target
    target.py LEM programs   run programs for those that this computer can run
"""

import concurrent.futures as futures
import os
import shutil
import subprocess
import sys
import tempfile

lem, how = os.path.abspath(sys.argv[1]), sys.argv[2]

SOURCE = """struct Pair { a: u16, b: u64 }

static NUMBERS: [u32; 3] = [1, 2, 3];
static NAMES: [&str; 2] = ["one", "two"];

#[export]
fn sum(n: u32, p: &Pair) -> u64 {
    let mut all = p.a as u64 + p.b;

    for i in 0..n { all += NUMBERS[i as usize % 3] as u64; }

    all + NAMES[n as usize % 2].len() as u64
}
"""

ADD = """use alloc::{Bump, Vec};

#[global]
static MEMORY: Bump<65536> = Bump::new();

#[export]
fn sum(n: i32) -> i32 {
    let mut v = Vec::<i32>::new();

    for i in 0..n { v.push(i); }

    let mut all = 0;

    for x in v.all() { all += *x; }

    all
}
"""

MAIN = """fn main() -> i32 { println!("lime ", 0.1 + 0.2); 7 }
"""


def run(*args):
    return subprocess.run(args, capture_output=True, text=True, timeout=100)


def write(path, text):
    with open(path, "w", encoding="utf-8") as file:
        file.write(text)


def make(target):
    """Return what is wrong with an object file for TARGET, or nothing."""
    done = run(lem, "build", "-b:obj", "-o:fast", "-x", target, "-p",
               target.replace("/", "-"), "sum.em")
    out = done.stdout + done.stderr

    # LLVM can be built without some processors, and has some only as text.
    if done.returncode == 0 or "LLVM makes no" in out or "LLVM cannot make" in out:
        return ""

    return f"{target}: {out}"


def objects():
    write("sum.em", SOURCE)
    names = [x.split()[0] for x in run(lem, "targets").stdout.splitlines() if "/" in x]
    assert len(names) > 200, names

    with futures.ThreadPoolExecutor(4) as pool:
        bad = [x for x in pool.map(make, names) if x]

    print(f"{len(names) - len(bad)} of {len(names)} targets")
    assert not bad, "\n".join(bad)


def programs():
    write("add.em", ADD)
    write("main.em", MAIN)

    if shutil.which("node"):
        for level in "none", "fast":
            made = run(lem, "build", "-b:dyn", f"-o:{level}", "-x", "none/wasm32",
                       "-p", "add.wasm", "add.em")
            assert made.returncode == 0, made.stderr
            script = ("WebAssembly.instantiate(require('fs').readFileSync('add.wasm'), {})"
                      ".then(m => console.log(m.instance.exports.sum(1000)))")
            assert run("node", "-e", script).stdout.strip() == "499500"

        print("ok none/wasm32")

    if shutil.which("wine") and os.path.exists("/usr/x86_64-w64-mingw32"):
        made = run(lem, "build", "-x", "windows/x86_64-gnu", "-p", "main.exe", "main.em")
        assert made.returncode == 0, made.stderr
        os.environ["WINEDEBUG"] = "-all"
        done = run("wine", "main.exe")
        assert done.returncode == 7 and "lime 0.30000000000000004" in done.stdout, done
        print("ok windows/x86_64-gnu")

    if os.path.exists("/usr/lib32/libc.so.6"):
        done = run(lem, "run", "-x", "linux/x86-gnu", "main.em")
        assert done.returncode == 7 and "lime 0.30000000000000004" in done.stdout, done
        print("ok linux/x86-gnu")


os.environ.setdefault("ASAN_OPTIONS", "detect_leaks=0:use_sigaltstack=0")

with tempfile.TemporaryDirectory() as folder:
    os.chdir(folder)
    {"objects": objects, "programs": programs}[how]()
    os.chdir("/")
