"""program.py KIND WORDS... : runs one program of the tree, alone in its box, and tells what it came to.

    KIND SCRIPT PROGRAM SYMBOLIZER      a test or a fuzz run, started as Buck2 would, by the script of the gate
    file FILE                           a Python test

The program could change every line that is said here. So buildhand takes them as words about this one program, and about nothing else.
"""

import json
import re
import subprocess
import sys
import tempfile

import hand

SECONDS, SHOWN = 600, 6000
OUT = tempfile.gettempdir()


def show(text):
    print("\n".join(f"| {line}" for line in text[-SHOWN:].splitlines()), flush=True)


def text_of(path):
    """What a program wrote there; nothing when there is no such file."""
    try:
        with open(path, encoding="utf-8", errors="replace") as file:
            return file.read()
    except OSError:
        return ""


def read_results(text):
    """The tests of a results.jsonl; ValueError unless exactly one summary agrees with them."""
    rows = [json.loads(line) for line in text.split("\n") if line.strip()]
    tests = [row for row in rows if "summary" not in row]
    sums = [(row["summary"].get("total"), row["summary"].get("passed")) for row in rows if "summary" in row]
    if not tests or sums != [(len(tests), sum(row.get("status") == "pass" for row in tests))]:
        raise ValueError(f"not whole: {len(tests)} tests, summary {sums}")
    if len({row["id"] for row in tests}) != len(tests):
        raise ValueError("two tests have one name")
    return tests


def timed(row):
    return str(row.get("reason", "")).startswith("timeout after")


def start(script, program, symbolizer, names):
    """Runs the script of the gate, which writes a file for each of these names. Gives its exit code, what it said and the texts of the files."""
    room = tempfile.mkdtemp()
    files = [f"{room}/{name}" for name in names]
    ran = subprocess.run(["/bin/sh", script, program, *files, symbolizer], stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors="replace", check=False)
    show(ran.stdout)
    return ran.returncode, ran.stdout, [text_of(path) for path in files]


def test(watch, *words):
    """`late` means: nothing is wrong but a time limit, and the machine is shared. Then buildhand starts it again when it is quiet."""
    code, said, (text, report) = start(*words, ("results.jsonl", "san_report.txt"))
    if code:
        hand.tell("red", "", f"it could not run: {(said.strip().splitlines() or [''])[-1]}")
        return watch.end(False, said)
    try:
        rows = read_results(text)
    except (ValueError, TypeError, AttributeError, KeyError) as error:
        hand.tell("red", "", f"unreadable results: {error}")
        return watch.end(False)
    reds = [row for row in rows if row.get("status") != "pass"]
    if reds and all(map(timed, reds)):
        hand.tell("late")
    for row in reds:
        hand.tell("red", row["id"], f"{row.get('status')} {row.get('reason', '')}")
    if reds:
        show(report)
    hand.tell("count", len(rows))
    return watch.end(not reds)


def fuzz(watch, *words):
    code, said, (report, _, verdict) = start(*words, ("report.txt", "crash", "verdict"))
    verdict = verdict.strip()
    if code or verdict != "pass":
        show(report)
        hand.tell("red", "", verdict or f"no verdict, it ended with {code}")
        return watch.end(False, said if code else "")
    hand.tell("count", 1)
    return watch.end(True)


def file(watch, path):
    """A Python test. A file whose tests were all skipped proves nothing: a gap and no count."""
    try:
        ran = subprocess.run(["python3", "-B", path, "-v"], stdin=subprocess.DEVNULL, capture_output=True, text=True, errors="replace", timeout=SECONDS, check=False)
    except subprocess.TimeoutExpired:
        hand.tell("late")
        hand.tell("red", "", f"not done after {SECONDS} s")
        return watch.end(False)
    said = ran.stdout + ran.stderr
    show(said)
    failed = re.findall(r"^(?:FAIL|ERROR): (.+)$", said, re.MULTILINE)
    skips = sum(map(int, re.findall(r"^OK \((?:.*, )?skipped=(\d+)", said, re.MULTILINE)))  # a test can write between its name and this word
    why = re.search(r"skipped ['\"].*$", said, re.MULTILINE)
    count = re.search(r"^Ran ([1-9]\d*)", said, re.MULTILINE)
    if ran.returncode or failed:
        hand.tell("red", "", failed[0] if failed else f"ended with {ran.returncode}: {(said.strip().splitlines() or [''])[-1]}")
        return watch.end(False)
    if count and re.search(r"(^|\.{3} )ok$", said, re.MULTILINE):
        if skips:
            hand.tell("gap", f"{skips} tests did not run, first {why[0] if why else 'skipped'}")
        hand.tell("count", count[1])
    elif skips:
        hand.tell("gap", f"cannot run here: {why[0] if why else 'skipped'}")
    else:
        hand.tell("red", "", "no test ran")
    return watch.end(bool(count or skips))


KINDS = {"ctest_results": test, "fuzz_run": fuzz, "file": file}


if __name__ == "__main__":
    KINDS[sys.argv[1]](hand.Watch(OUT), *sys.argv[2:])
