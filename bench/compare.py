"""compare.py - Compares LEM with clang and rustc.

Part of the LEM project, under the MIT License.
SPDX-License-Identifier: MIT

    compare.py LEM [run|build]

`run` measures programs that do the same in the three languages, and `build` how fast each
compiler is with the same made-up program. All times are the least of some runs in turns.
"""

import os
import shutil
import subprocess
import sys
import tempfile
import time

here = os.path.dirname(os.path.abspath(__file__))
lem = os.path.abspath(sys.argv[1])
fast = os.environ.get("LEM_PROFILE", "speed")
what = sys.argv[2:] or ["run", "build"]
folder = tempfile.TemporaryDirectory()
os.chdir(folder.name)


def measure(args):
    """Return the milliseconds and the most MB that ARGS needs."""
    start = time.perf_counter()
    child = subprocess.Popen(args, stdout=subprocess.DEVNULL, stderr=subprocess.PIPE)
    err = child.stderr.read()
    _, status, usage = os.wait4(child.pid, 0)
    child.returncode = status

    if status:
        sys.exit(f"{args}: {status}\n{err.decode()[:2000]}")

    return (time.perf_counter() - start) * 1e3, usage.ru_maxrss / 1024


def fresh(args):
    shutil.rmtree(".lem", ignore_errors=True)

    return measure(args)


def commands(name, isfast):
    level = [f"-o:{fast}"] if isfast else ["-o:minimal"]

    return {
        "lem": [lem, "build", *level, "-p", "x.lem", f"{name}.em"],
        "clang": ["clang", "-O3" if isfast else "-O0", "-o", "x.clang", f"{name}.c", "-lm"],
        "rustc": ["rustc", "-Copt-level=3" if isfast else "-Copt-level=0",
                  "-Ccodegen-units=16", "-Awarnings", "-o", "x.rustc", f"{name}.rs"],
    }


def run():
    print("ms of the program with -o:speed, -O3 and opt-level=3, and its KB without symbols\n")
    print(f"{'':8}" + "".join(f"{x:>18}" for x in ("lem", "clang", "rustc")))

    for name in "sieve", "matrix", "bodies":
        for end in "em", "c", "rs":
            shutil.copy(f"{here}/run/{name}.{end}", ".")

        all_ = commands(name, True)

        for args in all_.values():
            fresh(args)

        best = {x: min(measure([f"./x.{x}"])[0] for _ in range(1)) for x in all_}

        for _ in range(6):
            for x in all_:
                best[x] = min(best[x], measure([f"./x.{x}"])[0])

        row = ""

        for x in all_:
            subprocess.run(["strip", f"x.{x}"], check=True)
            row += f"{best[x]:9.1f}{os.path.getsize(f'x.{x}') // 1024:6} KB"

        print(f"{name:8}{row}")


def program(n):
    """Return the same program with N functions in the three languages."""
    em, c, rs = [], ["#include <stdint.h>\n#include <stdlib.h>\n"], []
    em.append("struct Item { a: u32, b: u32 }\n")
    c.append("typedef struct { uint32_t a, b; } item;\n")
    rs.append("struct Item { a: u32, b: u32 }\n")

    for i in range(n):
        call = f"g{i - 1}(x, %s, k / 2)" if i else "k as u64"
        body = f"""fn g{i}(x: &Item, a: &[u32], k: u32) -> u64 {{
    let mut sum = 0u64;
    let mut i = 0usize;

    while i < a.len() {{
        let v = a[i] ^ x.a;

        if v > x.b {{
            sum = sum + ((v % 1000) as u64);
        }} else {{
            sum = sum + 1;
        }}

        i += 1;
    }}

    if k == 0 {{
        return sum;
    }}

    sum + {call % 'a' if i else call}
}}
"""
        em.append(body)
        rs.append(body)
        c.append(f"""uint64_t g{i}(const item *x, const uint32_t *a, size_t n, uint32_t k) {{
    uint64_t sum = 0;
    size_t i = 0;

    while (i < n) {{
        if (i >= n) abort();

        uint32_t v = a[i] ^ x->a;

        if (v > x->b) {{
            sum = sum + v % 1000;
        }} else {{
            sum = sum + 1;
        }}

        i += 1;
    }}

    if (k == 0) {{
        return sum;
    }}

    return sum + {f'g{i - 1}(x, a, n, k / 2)' if i else 'k'};
}}
""")

    last = n - 1
    main = f"fn main() {{ let a = [1u32, 2, 3]; g{last}(&Item {{ a: 1, b: 2 }}, &a, 5); }}\n"
    em.append(main)
    rs.append(main)
    c.append("int main(void) { uint32_t a[] = { 1, 2, 3 }; item x = { 1, 2 }; ")
    c.append(f"g{last}(&x, a, 3, 5); }}\n")

    return "".join(em), "".join(c), "".join(rs)


def build():
    n = 2000

    for end, text in zip(("em", "c", "rs"), program(n)):
        open(f"big.{end}", "w", encoding="utf-8").write(text)

    lines = sum(1 for _ in open("big.em", encoding="utf-8"))
    print(f"\nms and MB of each compiler for {n} functions, {lines} lines\n")

    for isfast in False, True:
        all_ = commands("big", isfast)
        best = {}

        for _ in range(3):
            for x, args in all_.items():
                best[x] = min(best.get(x, (1e9, 0)), fresh(args))

        print("optimized" if isfast else "debug    ", " ".join(
            f"{x} {ms:8.1f} ms {mb:5.0f} MB  " for x, (ms, mb) in best.items()))

        # Now one function changes, and then nothing.
        text = open("big.em", encoding="utf-8").read()
        fresh(all_["lem"])
        again = min(measure(all_["lem"])[0] for _ in range(5))
        changed = []

        for i in range(5):
            new = text.replace("sum + 1;", f"sum + {i + 2};", 1)
            open("big.em", "w", encoding="utf-8").write(new)
            changed.append(measure(all_["lem"])[0])

        open("big.em", "w", encoding="utf-8").write(text)
        print(f"          lem again {again:.1f} ms, one function changed {min(changed):.1f} ms")

    checks = {
        "lem": [lem, "check", "big.em"],
        "clang": ["clang", "-fsyntax-only", "big.c"],
        "rustc": ["rustc", "--emit=metadata", "-Awarnings", "big.rs"],
    }
    print("check    ", " ".join(
        f"{x} {min(measure(a)[0] for _ in range(3)):8.1f} ms          " for x, a in checks.items()))


for x in what:
    {"run": run, "build": build}[x]()
