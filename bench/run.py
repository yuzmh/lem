"""run.py - Compares LEM with clang and rustc.

Part of the LEM project, under the MIT License.
SPDX-License-Identifier: MIT

    run.py LEM [run] [build] [native]

`run` measures the programs here, `build` the compilers, and `native` allows all instructions of
this processor. Times are the least of some runs in turns.
"""

import glob
import os
import pathlib
import subprocess
import sys
import tempfile
import time

HERE = os.path.dirname(os.path.abspath(__file__))
LEM = os.path.abspath(sys.argv[1])
NATIVE = "native" in sys.argv[2:]
NAMES = "lem", "clang", "rustc"
RUSTC = ["rustc", "--edition=2021", "-Awarnings"]


def command(who, source, out, fast=True):
    """Return how the compiler WHO makes OUT from SOURCE, without the ending."""
    if who == "lem":
        level = "max" if fast else "raw"
        return [LEM, "build", "-o", level, *["-a", "native"] * NATIVE, "-p", out,
                f"{source}.em"]

    if who == "clang":
        level = "-O3" if fast else "-O0"
        return ["clang", level, *["-march=native"] * NATIVE, "-o", out, f"{source}.c", "-lm"]

    level = ["-Copt-level=3", "-Ccodegen-units=1", "-Clto=fat", "-Cpanic=abort"] if fast else []
    return [*RUSTC, *level, *["-Ctarget-cpu=native"] * NATIVE, "-o", out, f"{source}.rs"]


def measure(args, folder):
    """Return the milliseconds and the most MB that ARGS needs in FOLDER."""
    start = time.perf_counter()
    child = subprocess.Popen(args, cwd=folder, stdout=subprocess.DEVNULL)
    _, status, usage = os.wait4(child.pid, 0)
    child.returncode = status

    if status:
        sys.exit(f"{args}: status {status}")
    return (time.perf_counter() - start) * 1e3, usage.ru_maxrss / 1024


def row(name, cells=NAMES):
    print(f"{name:10}" + "".join(f"{x:>18}" for x in cells), flush=True)


def run(folder):
    print(f"ms of the program, and its KB without symbols{', native' * NATIVE}\n")
    row("")

    for source in sorted(x[:-3] for x in glob.glob(f"{HERE}/*.em")):
        programs = {x: f"{folder}/{os.path.basename(source)}.{x}" for x in NAMES}

        for who, out in programs.items():
            measure(command(who, source, out), tempfile.mkdtemp(dir=folder))

        best = dict.fromkeys(NAMES, 1e9)

        for _ in range(5):
            for who, out in programs.items():
                best[who] = min(best[who], measure([out], folder)[0])

        subprocess.run(["strip", *programs.values()], check=True)
        row(os.path.basename(source),
            (f"{best[x]:.1f} {os.path.getsize(programs[x]) // 1024:5} KB" for x in NAMES))


def build(work, count=1000):
    """Each function of the made-up program loops over a slice. Ten call one another in a row."""
    folder = pathlib.Path(work)
    lem, c = ["struct Item { a: u32 }"], ["#include <stdint.h>\ntypedef struct { uint32_t a; } I;"]

    for i in range(count):
        more = f" + g{i - 1}(x, a, k / 2)" if i % 10 else ""
        lem.append(f"fn g{i}(x: &Item, a: &[u32], k: u32) -> u64 {{\n    let mut s = 0u64;\n"
                   "    for v in a { let v = *v ^ x.a; s += (v % 1000) as u64; }\n"
                   f"    if k == 0 {{ return s; }}\n    s{more}\n}}")
        c.append(f"uint64_t g{i}(const I *x, const uint32_t *a, uint32_t k) {{\n"
                 "    uint64_t s = 0;\n"
                 "    for (int j = 0; j < 3; j++) { uint32_t v = a[j] ^ x->a; s += v % 1000; }\n"
                 f"    if (k == 0) return s;\n    return s{more};\n}}")

    calls = range(9, count, 10)
    lem += ["fn main() {", "    let mut s = 0u64;",
            "    let (x, a) = (Item { a: 1 }, [1u32, 2, 3]);",
            *(f"    s ^= g{i}(&x, &a, {i});" for i in calls), "    println!(s);", "}"]
    c += ["#include <stdio.h>", "int main(void) {", "    uint64_t s = 0;", "    I x = {1};",
          "    uint32_t a[3] = {1, 2, 3};", *(f"    s ^= g{i}(&x, a, {i});" for i in calls),
          '    printf("%lu\\n", s);', "}"]
    texts = {"em": "\n".join(lem), "c": "\n".join(c)}
    texts["rs"] = texts["em"].replace("println!(", 'println!("{}", ')

    for end, text in texts.items():
        (folder / f"big.{end}").write_text(text + "\n")

    print(f"\nms and MB of each compiler for {count} functions\n")
    row("")

    for fast in False, True:
        best = {x: min(measure(command(x, f"{folder}/big", "out", fast),
                               tempfile.mkdtemp(dir=folder)) for _ in range(2)) for x in NAMES}
        row("optimized" if fast else "debug", (f"{t:.0f} {m:5.0f} MB" for t, m in best.values()))

    checks = [LEM, "check"], ["clang", "-fsyntax-only"], [*RUSTC, "--emit=metadata"]
    row("check", (f"{min(measure([*x, f'{folder}/big.{end}'], folder)[0] for _ in range(3)):.0f}"
                  for x, end in zip(checks, ("em", "c", "rs"))))

    # LEM keeps what did not change: the same again, and then with one function changed.
    args = command("lem", f"{folder}/big", "out")
    measure(args, folder)
    again = min(measure(args, folder)[0] for _ in range(3))
    changed = []

    for i in range(3):
        (folder / "big.em").write_text(texts["em"].replace("% 1000", f"% {999 - i}", 1))
        changed.append(measure(args, folder)[0])

    print(f"\nlem again {again:.0f} ms, one function changed {min(changed):.0f} ms")


with tempfile.TemporaryDirectory() as work:
    for part in [x for x in sys.argv[2:] if x != "native"] or ["run", "build"]:
        {"run": run, "build": build}[part](work)
