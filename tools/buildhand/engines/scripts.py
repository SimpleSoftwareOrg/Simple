"""scripts.py MODE [--not-here FILE] [--first PREFIX] -- NAME... : runs the Python tests tests/test_*.py of folders inside the box."""

import argparse
import glob
import os
import re
import subprocess

import hand

SECONDS = 600


def run(file):
    """`ran`, or `red` or `gap` with a reason. A file whose tests were all skipped proves nothing: a gap. `ran` names what was skipped beside others."""
    try:
        ran = subprocess.run(["python3", "-B", file, "-v"], stdin=subprocess.DEVNULL, capture_output=True, text=True, errors="replace", timeout=SECONDS, check=False)
    except subprocess.TimeoutExpired:
        return "red", f"not done after {SECONDS} s"
    said = ran.stdout + ran.stderr
    print("\n".join(f"| {line}" for line in said.splitlines()[-200:]), flush=True)
    failed = re.findall(r"^(?:FAIL|ERROR): (.+)$", said, re.MULTILINE)
    if ran.returncode or failed:
        return "red", failed[0] if failed else f"ended with {ran.returncode}: {(said.strip().splitlines() or [''])[-1]}"
    skipped = re.findall(r"\.{3} (skipped .+)$", said, re.MULTILINE)
    if re.search(r"^Ran [1-9]", said, re.MULTILINE) and re.search(r"(^|\.{3} )ok$", said, re.MULTILINE):
        return "ran", f"{len(skipped)} tests did not run, first {skipped[0]}" if skipped else ""
    return ("gap", skipped[0]) if skipped else ("red", "no test ran")


def main():
    parser = argparse.ArgumentParser(prog="scripts")
    parser.add_argument("mode")
    parser.add_argument("--not-here", default="")
    parser.add_argument("--first", default="script:")
    parser.add_argument("--warm", action="store_true")
    parser.add_argument("names", nargs="+")
    given = parser.parse_args()
    missing, watch, right = {}, hand.Watch("/tmp"), True
    if os.path.isfile(given.not_here):
        with open(given.not_here, encoding="utf-8") as file:
            missing = dict(line.split(maxsplit=1) for line in file if line.strip() and not line.startswith("#"))
    for name in given.names:
        files = sorted(glob.glob(f"{name.removeprefix(given.first)}/tests/test_*.py"))
        if not files:
            right = False
            hand.tell("red", name, "it has no such test")
            continue
        if given.mode != "release":
            hand.tell("ran", name)
            continue
        words = []
        for file in files:
            word, why = ("gap", missing[file].strip()) if file in missing else run(file)
            words.append(word)
            if word == "red":
                right = False
                hand.tell("red", f"{name} {file.rsplit('/', 1)[1]}", why)
            elif word == "gap":
                hand.tell("gap", f"{file} cannot run here: {why}")
            elif why:
                hand.tell("gap", f"{file}: {why}")
        if set(words) != {"gap"}:
            hand.tell("ran", name)
    watch.end(right)


if __name__ == "__main__":
    main()
