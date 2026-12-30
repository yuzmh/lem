"""fuzz.py - Looks for programs that the compiler does not survive.

Part of the LEM project, under the MIT License.
SPDX-License-Identifier: MIT

    fuzz.py LEM break SECONDS [SEED]    change the tests at random, and check them
    fuzz.py LEM compare COUNT [SEED]    make programs that compute, and compare results

`break` needs a compiler with sanitizers. An error in the program is fine, but a crash is not.
`compare` runs each expression in the compiler, in a debug and in a release build, and
computes it here as well. A program that fails either way is kept, and its path is printed.
"""

import concurrent.futures as futures
import glob
import os
import random
import re
import subprocess
import sys
import tempfile
import time

here = os.path.dirname(os.path.abspath(__file__))
token = re.compile(r"\w+|\s+|//.*|\"[^\"]*\"|[^\w\s]")


def keep(text, what):
    path = os.path.join(tempfile.gettempdir(), f"lem-{what}-{abs(hash(text)):x}.em")
    open(path, "w", encoding="utf-8").write(text)

    return path


def change(rnd, texts):
    """Return a text with a few random changes of tokens."""
    parts = token.findall(rnd.choice(texts))
    other = token.findall(rnd.choice(texts))

    for _ in range(rnd.randint(1, 6)):
        i = rnd.randrange(len(parts))
        n = rnd.randint(1, 8)
        how = rnd.randrange(6)

        if how == 0:
            del parts[i : i + n]
        elif how == 1:
            parts[i:i] = parts[i : i + n]
        elif how == 2:
            j = rnd.randrange(len(other))
            parts[i:i] = other[j : j + n * 4]
        elif how == 3:
            parts[i] = rnd.choice(other)
        elif how == 4:
            j = rnd.randrange(len(parts))
            parts[i], parts[j] = parts[j], parts[i]
        else:
            parts[i] = rnd.choice(
                ["0", "-1", "&", "&mut ", "*", "{", "}", "(", ")", "<", ">", "::", "self", "Self"]
                + ["#", "return ", "match ", "..", "\0", "é", str(2**128 - 1)]
            )

        parts = parts or [" "]

    return "".join(parts)


def survives(lem, text, folder, name):
    path = os.path.join(folder, name)
    open(path, "w", encoding="utf-8").write(text)

    try:
        done = subprocess.run(
            [lem, "check", path], cwd=folder, capture_output=True, timeout=30
        )
    except subprocess.TimeoutExpired:
        return "it does not end"

    if done.returncode not in (0, 1) or b"runtime error" in done.stderr:
        return done.stderr.decode(errors="replace")[:1500] or f"exit {done.returncode}"

    return None


def break_(lem, seconds, seed):
    texts = [
        # This one runs until the compiler stops it, which takes too long here.
        re.sub(r"const LOOP.*\n.*forever.*", "", open(f, encoding="utf-8").read())
        for f in sorted(glob.glob(here + "/run/*.em") + glob.glob(here + "/bad/*.em"))
    ]
    rnd = random.Random(seed)
    end = time.time() + seconds
    count, found = 0, {}

    with tempfile.TemporaryDirectory() as folder, futures.ThreadPoolExecutor(
        os.cpu_count() - 2
    ) as pool:
        while time.time() < end:
            batch = [change(rnd, texts) for _ in range(100)]
            work = pool.map(
                lambda x: survives(lem, x[1], folder, f"f{x[0]}.em"), enumerate(batch)
            )

            for text, bad in zip(batch, work):
                count += 1

                if bad:
                    where = re.findall(r"(\w+\.(?:c|h|re|cc):\d+)", bad)
                    key = where[0] if where else bad[:60]

                    if key not in found:
                        found[key] = 0
                        print(f"{keep(text, 'break')}\n{bad}\n", flush=True)

                    found[key] += 1

    print(f"{count} programs, {len(found)} kinds of crashes: {found}")

    return bool(found)


kinds = {f"{s}{b}": (s == "i", b) for s in "ui" for b in (8, 16, 32, 64, 128)}


def fit(v, t):
    signed, bits = kinds[t]
    v &= (1 << bits) - 1

    return v - (1 << bits) if signed and v >> (bits - 1) else v


class Panic(Exception):
    pass


def tree(rnd, t, names, depth):
    """Return an expression of the type T as text, and a function for its value."""
    signed, bits = kinds[t]

    if depth == 0 or rnd.random() < 0.15:
        mine = [n for n in names if names[n] == t]

        if mine and rnd.random() < 0.7:
            n = rnd.choice(mine)
            return n, lambda e: e[n]

        v = fit(rnd.choice([rnd.getrandbits(bits), rnd.randrange(10), -1, 1 << (bits - 1)]), t)

        return f"({v}{t})" if v >= 0 else f"(-{-v}{t})", lambda e: v

    how = rnd.randrange(10)

    if how == 0:
        u = rnd.choice(list(kinds))
        a, fa = tree(rnd, u, names, depth - 1)

        return f"({a} as {t})", lambda e: fit(fa(e), t)

    if how == 1:
        u = rnd.choice(list(kinds))
        a, fa = tree(rnd, u, names, depth - 1)
        b, fb = tree(rnd, u, names, depth - 1)
        c, fc = tree(rnd, t, names, depth - 1)
        d, fd = tree(rnd, t, names, depth - 1)
        op = rnd.choice(["<", "<=", "==", "!=", ">", ">="])
        test = {
            "<": lambda x, y: x < y, "<=": lambda x, y: x <= y, "==": lambda x, y: x == y,
            "!=": lambda x, y: x != y, ">": lambda x, y: x > y, ">=": lambda x, y: x >= y,
        }[op]

        return (
            f"(if {a} {op} {b} {{ {c} }} else {{ {d} }})",
            lambda e: fc(e) if test(fa(e), fb(e)) else fd(e),
        )

    a, fa = tree(rnd, t, names, depth - 1)

    if how == 2:
        k = rnd.randrange(bits)
        left = rnd.random() < 0.5

        return (
            f"({a} {'<<' if left else '>>'} {k})",
            lambda e: fit(fa(e) << k if left else fa(e) >> k, t),
        )

    b, fb = tree(rnd, t, names, depth - 1)
    op = rnd.choice(["+", "-", "*", "/", "%", "&", "|", "^", "+%", "-%", "*%"])

    def value(e):
        x, y = fa(e), fb(e)

        if op in "/%":
            if y == 0:
                raise Panic

            q = abs(x) // abs(y) * (1 if (x < 0) == (y < 0) else -1)

            if fit(q, t) != q:
                raise Panic

            return q if op == "/" else x - q * y

        v = {
            "+": x + y, "-": x - y, "*": x * y, "&": x & y, "|": x | y, "^": x ^ y,
        }[op[0]]

        if op in "+-*" and fit(v, t) != v:
            raise Panic

        return fit(v, t)

    return f"({a} {op} {b})", value


def function(rnd, t, names):
    """Return a body with names for its parts, which all later parts can use."""
    seen, parts, text = dict(names), [], ""

    for i in range(rnd.randint(0, 5)):
        u = rnd.choice(list(kinds))
        a, fa = tree(rnd, u, seen, rnd.randint(1, 3))
        text += f"let v{i}: {u} = {a}; "
        seen[f"v{i}"] = u
        parts.append((f"v{i}", fa))

    a, fa = tree(rnd, t, seen, rnd.randint(1, 4))

    def value(e):
        e = dict(e)

        for name, f in parts:
            e[name] = f(e)

        return fa(e)

    return text + a, value


def compare(lem, count, seed):
    """Check COUNT expressions, many of them in one program."""
    rnd = random.Random(seed)
    text, stops = {}, 0

    for i in range(count):
        names = {f"x{k}": rnd.choice(list(kinds)) for k in range(4)}
        t = rnd.choice(list(kinds))
        body, value = function(rnd, t, names)

        for _ in range(8):
            env = {
                n: fit(rnd.choice([rnd.getrandbits(128), rnd.randrange(20)]), u)
                for n, u in names.items()
            }

            try:
                want = value(env)
                break
            except Panic:
                want = None

        params = ", ".join(f"{n}: {u}" for n, u in names.items())
        args = ", ".join(str(v) for v in env.values())
        text[i] = [f"const fn calc{i}({params}) -> {t} {{ {body} }}"]

        if want is None:
            stops += 1
            text[i].append(f"#[test(panic)] fn t{i}() {{ calc{i}({args}); }}")
        else:
            text[i].append(f"const C{i}: {t} = calc{i}({args});")
            text[i].append(
                f"#[test] fn t{i}() {{ assert!(calc{i}({args}) == {want}); "
                f"assert!(C{i} == {want}); }}"
            )

    bad = False

    with tempfile.TemporaryDirectory() as folder:
        path = os.path.join(folder, "compare.em")

        # A part that always fails is an error, and that is right. So leave these out.
        while True:
            lines, owner = [], []

            for i, own in text.items():
                lines += own
                owner += [i] * len(own)

            open(path, "w", encoding="utf-8").write("\n".join(lines) + "\n")
            done = subprocess.run(
                [lem, "check", path], cwd=folder, capture_output=True, text=True
            )
            wrong = {int(n) for n in re.findall(r"em:(\d+):\d+: error: this \w+", done.stderr)}

            if not wrong:
                break

            for i in {owner[n - 1] for n in wrong}:
                del text[i]

        for flags in [], ["-o:speed"]:
            done = subprocess.run(
                [lem, "test", path, *flags], cwd=folder, capture_output=True, text=True
            )
            out = done.stdout + done.stderr
            print(f"{len(text)} expressions {flags}: {out.strip().splitlines()[-1]}")

            if done.returncode:
                bad = True
                failed = [x for x in out.split("\n") if "FAILED" in x or "error" in x]
                print(keep("\n".join(lines), "compare"), "\n".join(failed[:12]))

    return bad


os.environ.setdefault("ASAN_OPTIONS", "detect_leaks=0:use_sigaltstack=0")
lem, how, size = os.path.abspath(sys.argv[1]), sys.argv[2], int(sys.argv[3])
seed = int(sys.argv[4]) if len(sys.argv) > 4 else 1
sys.exit((break_ if how == "break" else compare)(lem, size, seed))
