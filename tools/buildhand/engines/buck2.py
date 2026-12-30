"""buck2.py MODE [OPTION...] -- NAME... : builds the names with Buck2 inside the box, and starts no program of the tree.

A name is a package, //lib/a: , or one target. For each target that would run a program, Buck2 builds all that this run needs, and a line `hand test`
tells how to start it. buildhand does that, in a box of its own. Each action that Buck2 ran must be one of a list of kinds that start no such program.
"""

import argparse
import hashlib
import json
import os
import re
import subprocess
import sys
import tempfile
import threading

import hand

ERROR = re.compile(r"(error: |undefined reference|undefined symbol|multiple definition|exceeds limit|does not exist|Error )")
FAILED = re.compile(r"Action failed: (\S+) ")
STAMP = re.compile(r"^\[[^]]*\] *")
CAUSE = re.compile(r"\d+: (.+)")
CELL = re.compile(r"^[a-z0-9_]*//")
OWNER = re.compile(r"\(target: `(\S+) ")
AT_ONCE = 500
HARMLESS = {"Write", "SymlinkedDir", "Copy", "DownloadFile"}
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

    def asked(self, question):
        """Exit code, the targets, and what Buck2 said."""
        code, out, said = self.call("uquery", *self.flags, question)
        return code, sorted(plain(line) for line in out.split() if "//" in line), said

    def build(self, targets, report):
        """The rows of the report. `targets` go through a file, because they can be thousands."""
        with open(f"{report}.targets", "w", encoding="utf-8") as file:
            file.write("".join(f"{target}\n" for target in targets))
        code, _, said = self.call("build", *self.flags, "--console", "simple", "--keep-going", "--skip-incompatible-targets", "--build-report", report, "--event-log", f"{report}.json-lines",
                                  "-j", str(self.given.jobs), f"@{report}.targets")
        try:
            with open(report, encoding="utf-8") as file:
                return code, {plain(target): row for target, row in json.load(file)["results"].items()}, said
        except (OSError, ValueError, KeyError):
            return code or 1, None, said

    def beside(self, report):
        """What is wrong with the actions that the last build ran, by its own log; nothing when each is of a kind on the list."""
        seen = 0
        with open(f"{report}.json-lines", encoding="utf-8", errors="replace") as file:
            for line in file:
                if '"ActionExecution"' in line:
                    action = json.loads(line).get("Event", {}).get("data", {}).get("SpanEnd", {}).get("data", {}).get("ActionExecution")
                    seen += bool(action)
                    if action and action["kind"] not in HARMLESS and action["name"]["category"] not in self.given.only:
                        return f"Buck2 ran an action {action['name']['category']}, and nobody knows that it starts no program of the tree"
        return "" if seen or self.worked() == set() else "the log of Buck2 names no action"

    def starts(self, kind, targets):
        """{target: (text of its script, program, symbolizer)}, as Buck2 itself would start them."""
        code, out, _ = self.call("aquery", *self.flags, "--json", "--output-attribute", "^(category|cmd|identifier|contents)$", f"deps(set({' '.join(targets)}), 1)", quiet=True)
        if code:
            return {}
        texts, found = {}, {}
        for name, row in json.loads(out).items():
            owner = OWNER.match(name)
            if owner and row.get("identifier") == "run.sh":
                texts[plain(owner[1])] = row["contents"]
            elif owner and row.get("category") == kind:
                found[plain(owner[1])] = row["cmd"].strip("[]").split(", ")
        return {target: (texts[target], words[2], words[-1]) for target, words in found.items() if target in texts and words[0] == "/bin/sh" and words[1].endswith("/run.sh")}

    def worked(self):
        """The targets for which the last build ran a program here."""
        code, out, _ = self.call("log", "what-ran", "--format", "json", quiet=True)
        if code:
            return None
        rows = (json.loads(line) for line in out.splitlines() if line.startswith("{"))
        return {plain(row["identity"].split(" ")[0]) for row in rows if row["reproducer"]["executor"] == "Local"}


def skipped(row):
    """A target that is not for this platform."""
    return row.get("success") == "SUCCESS" and not row.get("configured") and not row.get("outputs")


def causes(lines):
    """{target: the first error under its action that failed}. Targets that only wait for such a one are not named."""
    reds, target, told = {}, None, set()
    for line in lines:
        found = FAILED.search(line)
        if found:
            target = plain(found.group(1))
            reds.setdefault(target, line[found.start():].strip())
        elif target and target not in told and ERROR.search(line):
            reds[target] = first_error(line, "")
            told.add(target)
    return reds


def programs(tool, kind, targets):
    """In portions, because one word of a command line has a limit."""
    return next(filter(None, (portion(tool, kind, targets[at:at + AT_ONCE]) for at in range(0, len(targets), AT_ONCE))), "")


def portion(tool, kind, targets):
    """One line for each target that runs a program: its name comes from buildhand's list, and the number stands for all that the run depends on."""
    starts, folder = tool.starts(kind, targets), f"{tool.given.out}/hand"
    os.makedirs(folder, exist_ok=True)
    for target in targets:
        if target not in starts or not os.path.isfile(starts[target][1]):
            return f"Buck2 does not tell how {target} starts"
        text, program, symbolizer = starts[target]
        with open(program, "rb") as file:
            stamp = hashlib.sha256("\0".join([kind, hashlib.sha256(file.read()).hexdigest(), text, program, symbolizer]).encode()).hexdigest()
        with open(f"{folder}/{stamp}.sh", "w", encoding="utf-8") as file:
            file.write(text)
        name = next(name for name in tool.given.names if holds(name, target))
        hand.tell("test", name, target, stamp, kind, f"{folder}/{stamp}.sh", program, symbolizer)
    return ""


def judge(names, rows, reds, worked, warm, why):
    """One line for each name that all its targets came to an end for, and one gap for the names that have nothing to build here."""
    idle = [name for name in names if (own := [row for target, row in rows.items() if holds(name, target)]) and all(map(skipped, own))]
    if idle:
        hand.tell("gap", f"nothing for this platform in {len(idle)} names, first {idle[0]}")
    for name in names:
        own = {target: row for target, row in rows.items() if holds(name, target)}
        if own and all(row.get("success") == "SUCCESS" for row in own.values()):
            hand.tell("ran" if not warm or worked is None or any(target in own for target in worked) else "stored", name)
        elif not any(holds(name, red) for red in reds) and not own:
            reds[name] = why
    for name, text in reds.items():
        hand.tell("red", name, text)


def unknown(again, name, watch, said, code):
    """An end without results. A fault of the package files says the same words when it is asked again; for all else nobody knows the reason."""
    why = cause(said)
    if why and not hand.MACHINE.search(said) and cause(again()) == why:
        hand.tell("red", name, why)
        return watch.end(False)
    return watch.end(False, said, f"the build ended with {code} and named no reason")


def wanted(tool, kind, names):
    """What runs a program, and all else. A name that Buck2 cannot load spoils the question for all of them."""
    whole = f"set({' '.join(names)})"
    code, runs, said = tool.asked(f"kind('^{kind}$', {whole})")
    if not code and tool.given.mode != "fuzz":
        code, others, said = tool.asked(f"{whole} - kind('^{kind}$', {whole})")
        return code, runs, others, said
    return code, runs, [], said


def build(given, watch):
    tool, names, room = Buck2(given), given.names, tempfile.mkdtemp()
    kind = given.fuzz if given.mode == "fuzz" else given.tests
    code, runs, others, said = wanted(tool, kind, names)
    if code:
        return unknown(lambda: wanted(tool, kind, names)[3], names[0], watch, said, code)
    if given.mode == "fuzz":
        for name in names:
            if not any(holds(name, target) for target in runs):
                hand.tell("ran", name)
        names = [name for name in names if any(holds(name, target) for target in runs)]
        if not runs:
            return watch.end(True)
    asked = [f"{target}[needed]" for target in runs] + others
    code, rows, said = tool.build(asked, f"{room}/report.json")

    def again():
        return tool.build(asked, f"{room}/again.json")[2]

    if rows is None:
        return unknown(again, names[0], watch, said, code)
    try:
        beside = tool.beside(f"{room}/report.json")
    except (OSError, ValueError, KeyError, TypeError, AttributeError) as error:
        return watch.end(False, unknown=f"the log of Buck2 cannot be read: {type(error).__name__} {error}")
    if beside:
        return watch.end(False, unknown=beside)
    reds = causes(said.splitlines())
    ready = [target for target in runs if (row := rows.get(target, {})).get("success") == "SUCCESS" and not skipped(row)]
    reds |= {target: "nothing says that its program may run" for target in ready if not rows[target].get("outputs", {}).get("needed")}
    lost = programs(tool, kind, [target for target in ready if target not in reds])
    if lost:
        return watch.end(False, unknown=lost)
    unsaid = [target for target in [*runs, *others] if target not in rows]
    if unsaid and not code:
        return watch.end(False, unknown=f"Buck2 says nothing about {unsaid[0]}")
    judge(names, rows, reds, tool.worked(), given.warm, first_error(said, "it has no such target"))
    if code and not reds:
        return unknown(again, names[0], watch, said, code)
    if not ready and given.mode != "fuzz":
        hand.tell("gap", f"{given.mode}: no test ran")
    return watch.end(not code and not reds, said)


def main():
    parser = argparse.ArgumentParser(prog="buck2")
    parser.add_argument("mode")
    parser.add_argument("--buck2", default="buck2")
    parser.add_argument("--config", required=True)
    parser.add_argument("--platform", required=True)
    parser.add_argument("--set", action="append", default=[])
    parser.add_argument("--tests", default="ctest_results")
    parser.add_argument("--fuzz", default="fuzz_run")
    parser.add_argument("--only", type=lambda words: words.split(","), required=True)
    parser.add_argument("--jobs", type=int, default=16)
    parser.add_argument("--out", default="buck-out")
    parser.add_argument("--warm", action="store_true")
    parser.add_argument("names", nargs="+")
    given = parser.parse_args()
    build(given, hand.Watch(given.out))


if __name__ == "__main__":
    sys.exit(main())
