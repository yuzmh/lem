"""fuzz.py - Looks for programs that the compiler does not survive.

Part of the Melo project, under the MIT License.
SPDX-License-Identifier: MIT

    fuzz.py Melo break SECONDS [SEED]    change the tests at random, and check them
    fuzz.py Melo compare COUNT [SEED]    make programs that compute, and compare results

`break` needs a compiler with sanitizers. An error in the program is fine, but a crash is not.
`compare` runs each expression in the compiler, in a debug and in a release build, and
computes it here as well. A program that fails either way is kept, and its path is printed.
"""

import concurrent.futures as futures
import glob
import os
import random
import re
import shutil
import subprocess
import sys
import tempfile
import time

# Only Unix has it.
try:
    import resource
except ImportError:
    resource = None

HERE = os.path.dirname(os.path.abspath(__file__))
MAX = ["-o", "max"]
MOST = 600 << 20  # Bytes that the compiler may use for one program.
TOKEN = re.compile(r"\w+|\s+|//.*|\"[^\"]*\"|[^\w\s]")
ODD = ["0", "-1", "&", "&mut ", "*", "{", "}", "(", ")", "<", ">", "::", "self", "Self", "#",
       "return ", "match ", "..", "\0", "é", str(2**128 - 1)]


def write(path, text):
    with open(path, "w", encoding="utf-8") as file:
        file.write(text)

    return path


def keep(text, what):
    return write(os.path.join(tempfile.gettempdir(), f"melo-{what}-{abs(hash(text)):x}.me"), text)


def change(rnd, texts):
    """Return a text with a few random changes of tokens."""
    parts = TOKEN.findall(rnd.choice(texts))
    other = TOKEN.findall(rnd.choice(texts))

    for _ in range(rnd.randint(1, 6)):
        i, j = rnd.randrange(len(parts)), rnd.randrange(len(parts))
        n = rnd.randint(1, 8)
        how = rnd.randrange(6)

        if how == 0:
            del parts[i : i + n]
        elif how == 1:
            parts[i:i] = parts[i : i + n]
        elif how == 2:
            k = rnd.randrange(len(other))
            parts[i:i] = other[k : k + n * 4]
        elif how == 3:
            parts[i] = rnd.choice(other)
        elif how == 4:
            parts[i], parts[j] = parts[j], parts[i]
        else:
            parts[i] = rnd.choice(ODD)

        parts = parts or [" "]

    return "".join(parts)


def resident(pid):
    """Return the bytes of memory that a process uses."""
    try:
        with open(f"/proc/{pid}/statm", encoding="ascii") as file:
            return int(file.read().split()[1]) * resource.getpagesize()
    except (OSError, IndexError):
        return 0


def survives(melo, path):
    """Return what went wrong if the compiler did not survive PATH."""
    end = time.time() + 30

    with subprocess.Popen([melo, "check", path], cwd=os.path.dirname(path),
                          stdout=subprocess.DEVNULL, stderr=subprocess.PIPE) as run:
        while True:
            try:
                err = run.communicate(timeout=0.02)[1]
                break
            except subprocess.TimeoutExpired:
                # Many of these at once would take all memory of the computer.
                bad = ("it takes too much memory" if resident(run.pid) > MOST
                       else "it does not end" if time.time() > end else None)

                if bad:
                    run.kill()
                    return bad

    if run.returncode in (0, 1) and b"runtime error" not in err:
        return None

    return err.decode(errors="replace")[:1500] or f"exit {run.returncode}"


def break_(melo, seconds, seed):
    # The constant LOOP runs until the compiler stops it, which takes too long here.
    texts = [re.sub(r"const LOOP.*\n.*forever.*", "", open(f, encoding="utf-8").read())
             for f in sorted(glob.glob(f"{HERE}/run/*.me") + glob.glob(f"{HERE}/bad/*.me"))]
    rnd = random.Random(seed)
    end = time.time() + seconds
    count, found = 0, {}

    with tempfile.TemporaryDirectory() as folder, futures.ThreadPoolExecutor(
        max(1, os.cpu_count() - 2)
    ) as pool:
        while time.time() < end:
            batch = [change(rnd, texts) for _ in range(100)]
            paths = [write(f"{folder}/f{i}.me", text) for i, text in enumerate(batch)]

            for text, bad in zip(batch, pool.map(lambda p: survives(melo, p), paths)):
                count += 1

                if bad:
                    where = re.findall(r"\w+\.(?:c|h|re|cc):\d+", bad)
                    key = where[0] if where else bad[:60]

                    if key not in found:
                        print(f"{keep(text, 'break')}\n{bad}\n", flush=True)

                    found[key] = found.get(key, 0) + 1

    print(f"{count} programs, {len(found)} kinds of crashes: {found}")

    return bool(found)


# The integer types: whether they have a sign, and their bits.
KINDS = {f"{s}{b}": (s == "i", b) for s in "ui" for b in (8, 16, 32, 64, 128)}


def fit(v, t):
    signed, bits = KINDS[t]
    v &= (1 << bits) - 1

    return v - (1 << bits) if signed and v >> (bits - 1) else v


def exact(v, t):
    """Return V if it fits into T. The program panics otherwise, and so does this."""
    if fit(v, t) != v:
        raise ArithmeticError

    return v


def divide(x, y, t, rest):
    q = abs(x) // abs(y) * (1 if (x < 0) == (y < 0) else -1)
    exact(q, t)

    return x - q * y if rest else q


def tree(rnd, t, names, depth):
    """Return an expression of the type T, in Melo and in Python."""
    bits = KINDS[t][1]

    if depth == 0 or rnd.random() < 0.15:
        mine = [n for n in names if names[n] == t]

        if mine and rnd.random() < 0.7:
            n = rnd.choice(mine)
            return n, n

        v = fit(rnd.choice([rnd.getrandbits(bits), rnd.randrange(10), -1, 1 << (bits - 1)]), t)

        return (f"({v}{t})" if v >= 0 else f"(-{-v}{t})"), f"({v})"

    def sub(u):
        return tree(rnd, u, names, depth - 1)

    how = rnd.randrange(10)

    if how == 0:
        a, pa = sub(rnd.choice(list(KINDS)))

        return f"({a} as {t})", f"fit({pa}, {t!r})"

    if how == 1:
        u = rnd.choice(list(KINDS))
        (a, pa), (b, pb), (c, pc), (d, pd) = sub(u), sub(u), sub(t), sub(t)
        op = rnd.choice(["<", "<=", "==", "!=", ">", ">="])

        return f"(if {a} {op} {b} {{ {c} }} else {{ {d} }})", f"({pc} if {pa} {op} {pb} else {pd})"

    a, pa = sub(t)

    if how == 2:
        k = rnd.randrange(bits)
        op = rnd.choice(["<<", ">>"])

        return f"({a} {op} {k})", f"fit({pa} {op} {k}, {t!r})"

    b, pb = sub(t)
    op = rnd.choice(["+", "-", "*", "/", "%", "&", "|", "^", "+%", "-%", "*%"])

    if op in ("/", "%"):
        py = f"divide({pa}, {pb}, {t!r}, {op == '%'})"
    elif op in ("+", "-", "*"):
        py = f"exact({pa} {op} {pb}, {t!r})"
    else:
        py = f"fit({pa} {op[0]} {pb}, {t!r})"

    return f"({a} {op} {b})", py


def function(rnd, t, names):
    """Return a body with names for its parts, which later parts can use, in both."""
    seen, text, code = dict(names), "", ""

    for i in range(rnd.randint(0, 5)):
        u = rnd.choice(list(KINDS))
        a, pa = tree(rnd, u, seen, rnd.randint(1, 3))
        text += f"let v{i}: {u} = {a}; "
        code += f"v{i} = {pa}\n"
        seen[f"v{i}"] = u

    a, pa = tree(rnd, t, seen, rnd.randint(1, 4))

    return text + a, code + f"result = {pa}\n"


def evaluate(code, env):
    """Return the result of CODE with the values ENV, or nothing if it panics."""
    scope = {"fit": fit, "exact": exact, "divide": divide, **env}

    try:
        exec(code, scope)
    except ArithmeticError:
        return None

    return scope["result"]


def make(rnd, i):
    """Return the lines of one function and its test."""
    names = {f"x{k}": rnd.choice(list(KINDS)) for k in range(4)}
    t = rnd.choice(list(KINDS))
    body, code = function(rnd, t, names)

    # Look for values with which it does not panic.
    for _ in range(8):
        env = {n: fit(rnd.choice([rnd.getrandbits(128), rnd.randrange(20)]), u)
               for n, u in names.items()}
        want = evaluate(code, env)

        if want is not None:
            break

    params = ", ".join(f"{n}: {u}" for n, u in names.items())
    call = f"calc{i}({', '.join(map(str, env.values()))})"
    lines = [f"const fn calc{i}({params}) -> {t} {{ {body} }}"]

    if want is None:
        return lines + [f"#[test(panic)] fn t{i}() {{ {call}; }}"]

    return lines + [
        f"const C{i}: {t} = {call};",
        f"#[test] fn t{i}() {{ assert!({call} == {want}); assert!(C{i} == {want}); }}",
    ]


def compare(melo, count, seed):
    """Check COUNT expressions, many of them in one program."""
    rnd = random.Random(seed)
    parts = [make(rnd, i) for i in range(count)]
    bad = False

    def run(folder, *args):
        return subprocess.run([melo, *args], cwd=folder, capture_output=True, text=True)

    with tempfile.TemporaryDirectory() as folder:
        # A part that always fails is an error, and that is right. So leave these out.
        while True:
            text = "".join(f"{line}\n" for part in parts for line in part)
            path = write(f"{folder}/compare.me", text)
            errors = run(folder, "check", path).stderr
            wrong = {int(n) for n in re.findall(r"me:(\d+):\d+: error: this \w+", errors)}

            if not wrong:
                break

            owners = [i for i, part in enumerate(parts) for _ in part]
            parts = [p for i, p in enumerate(parts) if i not in {owners[n - 1] for n in wrong}]

        for flags in [], MAX:
            done = run(folder, "test", path, *flags)
            out = done.stdout + done.stderr
            print(f"{len(parts)} expressions {flags}: {out.strip().splitlines()[-1]}")

            if done.returncode:
                bad = True
                failed = [x for x in out.split("\n") if "FAILED" in x or "error" in x]
                print(keep(text, "compare"), "\n".join(failed[:12]))

        # The same through C, where each part is a test with a number.
        if shutil.which("cc"):
            run(folder, "test", "-b", "c", path)
            made = ["cc", "-O2", "-w", "-ffp-contract=off", "out/dev/compare.test.c", "-o", "made"]
            subprocess.run([*made, "-lm"], cwd=folder, check=True)
            wrong = []

            for i, part in enumerate(parts):
                done = subprocess.run([f"{folder}/made", str(i), "1"], capture_output=True)

                if (done.returncode != 0) != ("#[test(panic)]" in part[-1]):
                    wrong.append(i)

            print(f"{len(parts)} expressions through C: {len(wrong)} failed")

            if wrong:
                bad = True
                print(keep(text, "compare"), wrong[:12])

    return bad


# To keep the memory of each crash would take longer than the crash. A system that gives it to
# another program does so with a limit of 0, too, and only 1 is none.
if resource:
    resource.setrlimit(resource.RLIMIT_CORE, (1, 1))

os.environ.setdefault("ASAN_OPTIONS", "detect_leaks=0:use_sigaltstack=0")
melo, how, size = os.path.abspath(sys.argv[1]), sys.argv[2], int(sys.argv[3])
seed = int(sys.argv[4]) if len(sys.argv) > 4 else 1
sys.exit((break_ if how == "break" else compare)(melo, size, seed))
