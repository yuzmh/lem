"""check.py - Runs the tests of the language.

Part of the LEM project, under the MIT License.
SPDX-License-Identifier: MIT

    check.py LEM run FILE    compile FILE, and run its functions with #[test]
    check.py LEM fast FILE   the same, with -o:speed
    check.py LEM bad FILE    check that the errors of FILE are where they belong

    check.py LEM doc FILE    compile the examples of a page, and run their tests

In a file for `bad`, a comment `//! text` stands behind each line with an error, and the
error has this text. There must be no other errors.
"""

import os
import re
import subprocess
import sys
import tempfile


def run(lem, file, *flags, how="test"):
    with tempfile.TemporaryDirectory() as folder:
        done = subprocess.run(
            [lem, how, file, *flags],
            cwd=folder, capture_output=True, text=True, timeout=100,
        )

    print(done.stdout + done.stderr)

    return done.returncode


def bad(lem, file):
    with tempfile.TemporaryDirectory() as folder:
        done = subprocess.run(
            [lem, "check", file],
            cwd=folder, capture_output=True, text=True, timeout=100,
        )

    lines = open(file, encoding="utf-8").read().split("\n")
    want = {
        i + 1: line.split("//! ")[1] for i, line in enumerate(lines) if "//! " in line
    }
    have = {
        int(line): text
        for line, text in re.findall(r":(\d+):\d+: error: (.*)", done.stderr)
    }
    wrong = done.returncode != 1 or not want

    for line in sorted(want.keys() | have.keys()):
        if line not in have:
            print(f"{file}:{line}: missing: {want[line]}")
        elif line not in want:
            print(f"{file}:{line}: not expected: {have[line]}")
        elif want[line] not in have[line]:
            print(f"{file}:{line}: wrong text: {have[line]}")
        else:
            continue

        wrong = True

    if wrong:
        print(done.stderr)

    return int(wrong)


def doc(lem, file):
    """Each example is a program, or has tests, or both."""
    status = 0

    for i, part in enumerate(open(file, encoding="utf-8").read().split("```rust\n")[1:]):
        with tempfile.TemporaryDirectory() as folder:
            path = os.path.join(folder, f"example{i + 1}.em")
            open(path, "w", encoding="utf-8").write(part.split("```")[0])
            text = open(path, encoding="utf-8").read()

            if "#[test" in text:
                status |= run(lem, path)
            elif "#[bench" in text:
                status |= run(lem, path, how="bench")
            else:
                status |= run(lem, path, how="run")

    return status


lem, how, file = os.path.abspath(sys.argv[1]), sys.argv[2], os.path.abspath(sys.argv[3])
os.environ.setdefault("ASAN_OPTIONS", "detect_leaks=0:use_sigaltstack=0")

if how == "bad":
    sys.exit(bad(lem, file))
elif how == "doc":
    sys.exit(doc(lem, file))
else:
    sys.exit(run(lem, file, *["-o:speed"] * (how == "fast")))
