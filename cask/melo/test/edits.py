"""Compares a check after a change with one that knows nothing of the last.

    python3 cask/melo/test/edits.py MELO FOLDER SECONDS [SEED]

Changes sources of a copy of the cask or workspace in FOLDER at random, mostly in
bodies, and checks each time with what was kept and without. Both have to say the same.
With `-` as FOLDER, it makes functions that matter a lot to one another.
"""

import os
import random
import re
import shutil
import subprocess
import sys
import tempfile
import time

WORD = re.compile(r"[A-Za-z_][A-Za-z_0-9]*|\d+")


def check(melo, folder):
    """What a check says, and its code."""
    end = subprocess.run([melo, "check", "-j", "2"], cwd=folder, capture_output=True, timeout=60)
    return end.returncode, end.stderr


N = 12


def body(kind, k, rng):
    """A body for function `k` of `dense`, which is good by itself but maybe not for others."""
    if kind == "lend":
        last = rng.choice(["a", "b", "b", "b", '""', f"lend{rng.randrange(N)}(b, b)",
                           f"lend{rng.randrange(N)}(a, b)", "todo!()"])
    elif kind == "keep":
        last = rng.choice(["to.push(b);", "to.push(b);", "to.push(a);", "to.clear();"])
    elif kind == "count":
        last = rng.choice(["4", "4", "4", "2 + 2", "3", f"count{rng.randrange(N)}(b, b)"])
    else:
        last = rng.choice([f"quiet{rng.randrange(N)}(b, a)", "a.len()", "a.len()", "n", "n / 2",
                           "b.len() + n", "panic!()"])
    loop = ("for c in b.bytes() {\n        n = n *% 31 ^ *c as usize;\n    }\n\n    "
            "if n == 77 {\n        n = n *% 3 ^ b.len();\n    }\n\n    ")
    return f" {{\n    let mut n = {rng.randrange(9)}usize;\n\n    {loop}{last}\n}}"


HEADS = {"lend": "(a: &str, b: &str) -> &str", "keep": "(to: &mut Vec<&str>, a: &str, b: &str)",
         "count": "(a: &str, b: &str) -> usize", "quiet": "(a: &str, b: &str) -> usize"}


def dense(rng):
    """Functions of which each one matters to others, by name."""
    all = {}
    for k in range(N):
        for kind, head in HEADS.items():
            all[f"{kind}{k}"] = (head, " {\n    " + {
                "lend": "b", "keep": "to.push(b);", "count": "4", "quiet": "a.len()"}[kind] + "\n}")
        all[f"use{k}"] = ("() -> usize", f""" {{
    let (mut a, mut all) = (Str::from("a"), Vec::<&str>::new());
    let r = lend{k}(&a, "b");

    keep{k}(&mut all, &a, "b");
    a = Str::new();
    a.len() + r.len() + all.len() + ALL{k}.len() + calm{k}(r)
}}""")
    return all


def write(all):
    text = "use alloc::{Str, Vec};\n"
    for k in range(N):
        text += f'\nconst SIZE{k}: usize = count{k}("a", "b");\n'
        text += f"static ALL{k}: [u8; SIZE{k}] = [0, 0, 0, 0];\n"
        text += f"\n#[no_panic]\nfn calm{k}(a: &str) -> usize {{\n    quiet{k}(a, a)\n}}\n"
    for name, (head, rest) in all.items():
        text += f"\n{'pub ' if name.startswith('use') else ''}fn {name}{head}{rest}\n"
    return text


def compare(melo, folders, name, text):
    """What both checks say of `text` in the file `name`."""
    for folder in folders:
        with open(os.path.join(folder, name), "w", encoding="utf-8") as f:
            f.write(text)
    shutil.rmtree(os.path.join(folders[1], "out/.cache/last"), ignore_errors=True)
    return [check(melo, x) for x in folders]


def try_dense(melo, top, seconds, rng):
    """Changes one body at a time of functions that matter to others."""
    folders = [os.path.join(top, x) for x in ("fast", "full")]
    for x in folders:
        os.makedirs(os.path.join(x, "src"))
        with open(os.path.join(x, "cask.melo"), "w", encoding="utf-8") as f:
            f.write("name = dense\n")
    all, count, good, wrong = dense(rng), 0, 0, 0
    a, b = compare(melo, folders, "src/lib.me", write(all))
    if b != (0, b""):
        sys.exit(f"the first one is not good:\n{b[1].decode()[:2000]}")
    # Long bodies, which do not go into their callers.
    end = time.time() + seconds
    while time.time() < end:
        name = rng.choice([x for x in all if not x.startswith("use")])
        kind, old = name.rstrip("0123456789"), all[name]
        all[name] = (old[0], body(kind, name, rng))
        a, b = compare(melo, folders, "src/lib.me", write(all))
        count += 1
        good += b == (0, b"")
        if a != b:
            wrong += 1
            print(f"{name}{all[name][1]}\n  kept {a}\n  full {b}"[:1200], flush=True)
        if b != (0, b""):
            all[name] = old
    return count, good, wrong


def edit(text, rng):
    """The text with one small change of a line."""
    lines = text.split("\n")
    all = [i for i, x in enumerate(lines) if x.startswith("    ") and x.strip(" {}();")]
    if not all:
        return text
    i = rng.choice(all)
    line, how = lines[i], rng.randrange(8)
    near = WORD.findall("\n".join(lines[max(0, i - 12):i + 12]))
    words = list(WORD.finditer(line))
    if how == 0:
        del lines[i]
    elif how == 1:
        lines.insert(i, line)
    elif how == 2 and i + 1 < len(lines):
        lines[i], lines[i + 1] = lines[i + 1], line
    elif how == 3:
        old, new = rng.choice([("&", ""), ("mut ", ""), (".clone()", ""), ("?", ".get()"),
                               (" + ", " - "), ("==", "!="), ("&mut ", "&"), (" < ", " <= ")])
        lines[i] = line.replace(old, new, 1)
    elif how == 4:
        indent = line[:len(line) - len(line.lstrip())]
        lines.insert(i, indent + rng.choice(["panic!();", "let _ = 1;", "return;", "todo!();",
                                             "let unused = 2;", "// A comment."]))
    elif words:
        x = rng.choice(words)
        new = rng.choice(near) if how < 7 else str(rng.randrange(300))
        lines[i] = line[:x.start()] + new + line[x.end():]
    return "\n".join(lines)


def main():
    melo, source, seconds = os.path.abspath(sys.argv[1]), sys.argv[2], float(sys.argv[3])
    rng = random.Random(int(sys.argv[4]) if len(sys.argv) > 4 else None)
    top = tempfile.mkdtemp(prefix="melo-edits-")
    if source == "-":
        count, good, wrong = try_dense(melo, top, seconds, rng)
        print(f"{count} changes, {good} of them good, {wrong} with another answer")
        shutil.rmtree(top)
        return wrong > 0
    fast, full = os.path.join(top, "fast", "x"), os.path.join(top, "full", "x")
    # What a build.me does takes long, and is not what this is about.
    def skip(folder, names):
        has_cask = "cask.melo" in names
        return [x for x in names if x in ("out", "proof", "doc") or x.startswith(".")
                or x == "build.me" and has_cask]

    shutil.copytree(source, fast, ignore=skip)
    shutil.copytree(source, full, ignore=skip)
    files = [os.path.relpath(os.path.join(at, x), fast) for at, _, names in os.walk(fast)
             for x in names if x.endswith(".me") and "/src" in at and "/test/" not in at]
    count, good, wrong = 0, 0, 0
    end = time.time() + seconds
    code, said = check(melo, fast)
    if code or said:
        sys.exit(f"{source} has to be good before the first change:\n{said.decode()[:2000]}")
    while time.time() < end:
        name = rng.choice(files)
        with open(os.path.join(fast, name), encoding="utf-8") as f:
            old = f.read()
        new = old
        for _ in range(rng.choice([1, 1, 1, 2, 3])):
            new = edit(new, rng)
        if new == old:
            continue
        for folder in (fast, full):
            with open(os.path.join(folder, name), "w", encoding="utf-8") as f:
                f.write(new)
        shutil.rmtree(os.path.join(full, "out/.cache/last"), ignore_errors=True)
        a, b = check(melo, fast), check(melo, full)
        count += 1
        good += b[0] == 0
        if a != b:
            wrong += 1
            kept = os.path.join(top, f"wrong{wrong}.me")
            with open(kept, "w", encoding="utf-8") as f:
                f.write(new)
            print(f"{name}, in {kept}:\n  kept {a}\n  full {b}"[:1500], flush=True)
        # A good one can be the start of the next.
        if b[0] != 0 or rng.random() < 0.5:
            for folder in (fast, full):
                with open(os.path.join(folder, name), "w", encoding="utf-8") as f:
                    f.write(old)
    print(f"{count} changes, {good} of them good, {wrong} with another answer")
    if not wrong:
        shutil.rmtree(top)
    return wrong > 0


if __name__ == "__main__":
    sys.exit(main())
