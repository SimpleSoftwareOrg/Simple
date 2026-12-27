"""buck2.py MODE [OPTION...] -- NAME... : builds the names with Buck2 inside the box and tells what each of them came to.

A name is a package, //lib/a: , or one target. Test results are read from every results.jsonl, fuzz runs from their verdict file. Each of these
files must still have the digest that Buck2 wrote into its log when the program had ended.
"""

import argparse
import concurrent.futures
import glob
import hashlib
import json
import os
import re
import subprocess
import sys
import tempfile
import threading
import time

import hand

REPEATS, REPEAT_SECONDS, REPEATS_AT_ONCE = 2, 400, 3
ERROR = re.compile(r"(error: |undefined reference|undefined symbol|multiple definition|exceeds limit|does not exist|Error )")
FAILED = re.compile(r"Action failed: (\S+) ")
STAMP = re.compile(r"^\[[^]]*\] *")
CAUSE = re.compile(r"\d+: (.+)")
CELL = re.compile(r"^[a-z0-9_]*//")
SHORT = 8
HOME_SETTINGS = (".buckconfig.local", ".buckconfig.d")


def plain(target):
    return CELL.sub("//", target)


def first_error(said, other):
    return next((STAMP.sub("", line).strip() for line in said.splitlines() if ERROR.search(line)), other)


def cause(said):
    """The deepest reason that Buck2 gives for an end without results."""
    lines = [STAMP.sub("", line).strip() for line in said.splitlines()]
    deep = [found[1] for found in map(CAUSE.match, lines) if found]
    return deep[-1] if deep else first_error(said, "")


def holds(name, target):
    return target.startswith(name) if name.endswith(":") else target == name


class Buck2:
    def __init__(self, given):
        self.given = given
        self.flags = ["--config-file", given.config, "--target-platforms", given.platform.replace("{mode}", given.mode)]
        self.flags += [word for pair in given.set for word in ("-c", pair)]

    def call(self, command, *words, quiet=False):
        """Exit code, standard output and everything it said on the other channel, which also goes into the log."""
        left = [name for name in HOME_SETTINGS if os.path.lexists(os.path.join(os.environ["HOME"], name))]
        if left:
            hand.tell("fault", f"a program left {left[0]} in the home of the box, and Buck2 would read it")
            sys.exit(1)
        ran = subprocess.Popen([self.given.buck2, command, *words], stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                               text=True, errors="replace", env={**os.environ, "GIT_DIR": "/nonexistent"})
        said = []

        def follow():
            for line in ran.stderr:
                said.append(line)
                if not quiet and "Waiting on" not in line:
                    print(f"| {line}", end="", flush=True)

        reader = threading.Thread(target=follow)
        reader.start()
        out = ran.stdout.read()
        reader.join()
        return ran.wait(), out, "".join(said)

    def fuzz_targets(self, names):
        code, out, said = self.call("uquery", *self.flags, f"kind({self.given.fuzz}, set({' '.join(names)}))")
        return code, sorted(plain(line) for line in out.split() if "//" in line), said

    def build(self, names, report):
        code, _, said = self.call("build", *self.flags, "--console", "simple", "--keep-going", "--skip-incompatible-targets", "--build-report", report, "--event-log", f"{report}.json-lines",
                                  "-j", str(self.given.jobs), *names)
        try:
            with open(report, encoding="utf-8") as file:
                return code, {plain(target): row for target, row in json.load(file)["results"].items()}, said
        except (OSError, ValueError, KeyError):
            return code or 1, None, said

    def wrote(self, report):
        """{target: the short digests of all that its actions wrote}, from this build and, for what is stored, from those before it in this box."""
        kept, found = f"{self.given.out}/hand-{self.given.mode}.json", {}
        if os.path.isfile(kept):
            with open(kept, encoding="utf-8") as file:
                found = json.load(file)
        new = {}
        with open(f"{report}.json-lines", encoding="utf-8", errors="replace") as file:
            for line in file:
                if '"tiny_digest"' in line and '"ActionExecution"' in line:
                    action = json.loads(line)["Event"]["data"].get("SpanEnd", {}).get("data", {}).get("ActionExecution", {})
                    owner = (action.get("key", {}).get("owner") or {}).get("TargetLabel", {}).get("label")
                    if owner:
                        new.setdefault(plain(f"{owner['package']}:{owner['name']}"), []).extend(row["tiny_digest"] for row in action["outputs"])
        found |= new
        with open(kept, "w", encoding="utf-8") as file:
            json.dump(found, file)
        return found

    def worked(self):
        """The targets for which the last build ran a program here."""
        code, out, _ = self.call("log", "what-ran", "--format", "json", quiet=True)
        if code:
            return None
        rows = (json.loads(line) for line in out.splitlines() if line.startswith("{"))
        return {plain(row["identity"].split(" ")[0]) for row in rows if row["reproducer"]["executor"] == "Local"}


def outputs(row, name):
    return [path for paths in row.get("outputs", {}).values() for path in paths if os.path.basename(path) == name]


def skipped(row):
    """A target that is not for this platform."""
    return row.get("success") == "SUCCESS" and not row.get("configured") and not row.get("outputs")


def compared(rows, wrote):
    """The targets whose results are not those that Buck2 saw, those about which it says nothing, and the bytes that were compared: only these are judged."""
    other, silent, seen = [], [], {}
    for target, row in rows.items():
        files = outputs(row, "results.jsonl") if target.endswith("_results") else [f"{os.path.dirname(path)}/{name}" for path in outputs(row, "report.txt") for name in ("report.txt", "verdict")]
        files = [path for path in files if row.get("success") == "SUCCESS" and os.path.isfile(path)]
        if files and target not in wrote:
            silent.append(target)
        for path in files:
            seen[path] = bytes_of(path)
            if hashlib.sha256(seen[path]).hexdigest()[:SHORT] not in wrote.get(target, []) and target in wrote:
                other.append(target)
    return other, silent, seen


def timed(row):
    return row.get("status") != "pass" and str(row.get("reason", "")).startswith("timeout after")


def bytes_of(path):
    with open(path, "rb") as file:
        return file.read()


def read_results(data):
    """The tests of a results.jsonl; ValueError unless exactly one summary agrees with them."""
    rows = [json.loads(line) for line in data.decode("utf-8", "replace").split("\n") if line.strip()]
    tests = [row for row in rows if "summary" not in row]
    sums = [(row["summary"].get("total"), row["summary"].get("passed")) for row in rows if "summary" in row]
    if not tests or sums != [(len(tests), sum(row.get("status") == "pass" for row in tests))]:
        raise ValueError(f"not whole: {len(tests)} tests, summary {sums}")
    return tests


def repeat(path, rows, room):
    """Runs a test program again that failed only by its time limit, because the machine is shared. Only a whole run counts."""
    folder = os.path.dirname(path)
    name = os.path.basename(folder)[2:-len("_results__")]
    program, tools = f"{os.path.dirname(folder)}/__{name}__/{name}", sorted(glob.glob("buck-out/v2/art/toolchains/*/__llvm__/tree/bin/llvm-symbolizer"))
    for _ in range(REPEATS):
        if not any(map(timed, rows)) or not tools or not os.path.isfile(f"{folder}/run.sh"):
            break
        out = tempfile.mkdtemp(dir=room)
        try:
            words = ["/bin/sh", f"{folder}/run.sh", program, f"{out}/results.jsonl", f"{out}/san_report.txt", tools[0]]
            subprocess.run(words, timeout=REPEAT_SECONDS, stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, check=True)
            again = {row["id"]: row for row in read_results(bytes_of(f"{out}/results.jsonl"))}
        except (OSError, ValueError, KeyError, subprocess.SubprocessError):
            break
        if set(again) != {row["id"] for row in rows}:
            break
        rows = [again[row["id"]] if timed(row) or (again[row["id"]]["status"] != "pass" and not timed(again[row["id"]])) else row for row in rows]
    return rows


class Results:
    """What the report of a build says: the reds with their words, and the number of tests."""

    def __init__(self, rows, said, seen):
        self.rows, self.seen, self.reds, self.tests = rows, seen, {}, 0
        self.causes(said.splitlines())
        for target, row in rows.items():
            if row.get("success") == "SUCCESS":
                self.verdicts(target, row)
        tests = {target: outputs(row, "results.jsonl") for target, row in rows.items() if target.endswith("_results") and row.get("success") == "SUCCESS" and not skipped(row)}
        self.reds.update({target: "no results.jsonl" for target, paths in tests.items() if not paths})
        self.read([(target, path) for target, paths in tests.items() for path in paths])

    def causes(self, lines):
        """The first error under each action that failed. Targets that only wait for such a one are not named."""
        target, told = None, set()
        for line in lines:
            found = FAILED.search(line)
            if found:
                target = plain(found.group(1))
                self.reds.setdefault(target, line[found.start():].strip())
            elif target and target not in told and ERROR.search(line):
                self.reds[target] = first_error(line, "")
                told.add(target)

    def verdicts(self, target, row):
        for path in outputs(row, "report.txt"):
            said = self.seen.get(f"{os.path.dirname(path)}/verdict", b"no verdict").decode("utf-8", "replace").strip()
            self.tests += 1
            if said != "pass":
                self.reds[target] = said or "an empty verdict"
                print(self.seen.get(path, b"").decode("utf-8", "replace")[:6000])

    def read(self, files):
        whole, late = [], []
        for target, path in files:
            try:
                rows = read_results(self.seen.get(path, b""))
            except (ValueError, AttributeError) as error:
                self.reds[target] = f"unreadable results: {error}"
                continue
            only_time = any(map(timed, rows)) and all(timed(row) or row.get("status") == "pass" for row in rows)
            (late if only_time else whole).append((target, path, rows))
        with tempfile.TemporaryDirectory() as room, concurrent.futures.ThreadPoolExecutor(REPEATS_AT_ONCE) as pool:
            for (target, path, _), rows in zip(late, pool.map(lambda entry: repeat(entry[1], entry[2], room), late)):
                hand.tell("gap", f"{target} ran out of time and was run again")
                whole.append((target, path, rows))
        for target, _, rows in whole:
            self.tests += len(rows)
            for row in rows:
                if row.get("status") != "pass":
                    self.reds[f"{target} {row.get('id')}"] = f"{row.get('status')} {row.get('reason', '')}"


def judge(names, results, worked, warm, why):
    """One line for each name that all its targets came to an end for, and one gap for the names that have nothing to build here."""
    idle = [name for name in names if (rows := [row for target, row in results.rows.items() if holds(name, target)]) and all(map(skipped, rows))]
    if idle:
        hand.tell("gap", f"nothing for this platform in {len(idle)} names, first {idle[0]}")
    for name in names:
        rows = {target: row for target, row in results.rows.items() if holds(name, target)}
        if rows and all(row.get("success") == "SUCCESS" for row in rows.values()):
            own = worked is None or any(target in rows for target in worked)
            hand.tell("ran" if own or not warm else "stored", name)
        elif not any(holds(name, red.split(" ")[0]) for red in results.reds) and not rows:
            results.reds[name] = why
    for name, text in results.reds.items():
        hand.tell("red", name, text)


def unknown(again, name, watch, said, code):
    """An end without results. A fault of the package files says the same words when it is asked again; for all else nobody knows the reason."""
    why = cause(said)
    if why and not hand.MACHINE.search(said) and cause(again()) == why:
        hand.tell("red", name, why)
        return watch.end(False)
    return watch.end(False, said, f"the build ended with {code} and named no reason")


def build(given, watch):
    tool = Buck2(given)
    names, room = given.names, tempfile.mkdtemp()
    if given.mode == "fuzz":
        code, wanted, said = tool.fuzz_targets(names)
        if code:
            return unknown(lambda: tool.fuzz_targets(names)[2], names[0], watch, said, code)
        for name in names:
            if not any(holds(name, target) for target in wanted):
                hand.tell("ran", name)
        names = [name for name in names if any(holds(name, target) for target in wanted)]
        if not wanted:
            return watch.end(True)
    asked = wanted if given.mode == "fuzz" else names
    code, rows, said = tool.build(asked, f"{room}/report.json")

    def again():
        return tool.build(asked, f"{room}/again.json")[2]

    if rows is None:
        return unknown(again, asked[0], watch, said, code)
    try:
        other, silent, seen = compared(rows, tool.wrote(f"{room}/report.json"))
    except (OSError, ValueError, KeyError, TypeError, AttributeError) as error:
        return watch.end(False, unknown=f"the log of Buck2 cannot be read: {type(error).__name__} {error}")
    if other:
        return watch.end(False, unknown=f"the result of {other[0]} is not the one that its program wrote")
    if silent:
        hand.tell("gap", f"{len(silent)} results could not be compared with the log of Buck2, first {silent[0]}")
    results = Results(rows, said, seen)
    judge(names, results, tool.worked(), given.warm, first_error(said, "it has no such target"))
    if code and not results.reds:
        return unknown(again, asked[0], watch, said, code)
    if not results.tests and given.mode != "fuzz":
        hand.tell("gap", f"{given.mode}: no test ran")
    return watch.end(not code and not results.reds, said)


def main():
    parser = argparse.ArgumentParser(prog="buck2")
    parser.add_argument("mode")
    parser.add_argument("--buck2", default="buck2")
    parser.add_argument("--config", required=True)
    parser.add_argument("--platform", required=True)
    parser.add_argument("--set", action="append", default=[])
    parser.add_argument("--fuzz", default="fuzz_run")
    parser.add_argument("--jobs", type=int, default=16)
    parser.add_argument("--out", default="buck-out")
    parser.add_argument("--warm", action="store_true")
    parser.add_argument("names", nargs="+")
    given = parser.parse_args()
    build(given, hand.Watch(given.out))


if __name__ == "__main__":
    sys.exit(main())
