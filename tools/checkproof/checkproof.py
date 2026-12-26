"""checkproof.py pairs PAIRS CHECKS | good N CHECKS | new CHECK PAIR | more N, each with --out DIR: would a check have caught a known fault?

pairs runs each check on the code before and after each repair. good runs each check on the last N commits of the main line.
new makes the runs for the proof of one new check. more adds N older good versions to a question in DIR. The same pairs, good or new call again goes on where it stopped; a stopped more is continued with the call that began the question, because more N always adds N.
Exit 0: every run has its line in DIR/table.tsv. Exit 1: the same, but at least one run says 'machine failed'.
Exit 2: usage, or something cannot be read, made or removed; the lines already written stay.
Exit 143: stopped with SIGTERM; the command that ran then was ended first.
"""

import collections
import fcntl
import json
import os
import pathlib
import re
import signal
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import proof_plan
import proof_run
from proof_plan import InputError, Pair

HEAD = "checkproof\t1\n"
FIELDS = 13
CHECK_NAME = re.compile(r"check:[a-z0-9-]+|[A-Za-z0-9_.+-]+(?:/[A-Za-z0-9_.+-]+)*:[A-Za-z0-9_.+-]+")
PAIR_NAME = re.compile(r"[A-Za-z0-9#_.-]{1,60}")
MOST_VERSIONS = 1000
QUIET_WORDS = {"green", "nothing to judge"}
ALWAYS = {"out", "repo", "copies", "seconds"}
OWN = {"pairs": {"carry", "carry-from"}, "good": {"carry", "carry-from", "tip"}, "more": set()}
OWN["new"] = OWN["good"] | {"good", "began", "out-of"}


def lines_of(path, least, most):
    """The lines of a table with tabs; empty ones and those that begin with '# ' do not count."""
    try:
        lines = pathlib.Path(path).read_text("utf-8").splitlines()
    except (OSError, UnicodeDecodeError) as error:
        raise InputError(f"{path}: cannot be read ({type(error).__name__})") from error
    rows = [(number, line.split("\t", most - 1)) for number, line in enumerate(lines, 1) if line.strip() and not line.startswith("# ")]
    for number, row in rows:
        if len(row) < least or not all(field.strip() for field in row):
            raise InputError(f"{path}:{number}: {least} fields with tabs between them are needed")
    if not rows or len({row[0] for _, row in rows}) != len(rows):
        raise InputError(f"{path}: it is empty, or a name stands twice")
    return [row for _, row in rows]


def read_checks(path):
    rows = lines_of(path, 2, 2)
    wrong = [row[0] for row in rows if not CHECK_NAME.fullmatch(row[0]) or len(row[0].encode()) > 160]
    if wrong:
        raise InputError(f"{path}: '{wrong[0]}' is no name of a check")
    return rows


def read_pairs(path, repository):
    pairs = []
    for row in lines_of(path, 3, 4):
        name, before, after, test = [*row, "-"][:4]
        if not PAIR_NAME.fullmatch(name):
            raise InputError(f"{path}: '{name}' is no name of a repair")
        pairs.append(Pair(name, proof_plan.commit_of(repository, before), proof_plan.commit_of(repository, after), test))
    return pairs


def number(text, most):
    if not re.fullmatch("[1-9][0-9]{0,8}", text) or int(text) > most:
        raise InputError(f"'{text}': a number from 1 to {most} is needed")
    return int(text)


def question_of(command, plain, options, repository):
    """All that decides which runs are needed, with commits as numbers. It is stored, so a branch that moves later changes nothing."""
    first, second = plain
    checks, pairs, good = read_checks(first if command == "new" else second), [], 0
    if command == "good":
        good = number(first, MOST_VERSIONS)
    else:
        pairs = read_pairs(second if command == "new" else first, repository)
    if command == "new":
        good = number(options.get("good", "300"), MOST_VERSIONS)
        if len(checks) != 1 or len(pairs) != 1:
            raise InputError("new needs one check and one repair")
    wrong = [name for name in options.get("carry", []) if not proof_plan.FILE_NAME.fullmatch(name)]
    if wrong:
        raise InputError(f"--carry {wrong[0]}: a path inside of the tree is needed")
    named = {name: options.get(name, "") for name in ("began", "carry-from", "out-of")}
    commits = {name.replace("-", "_"): proof_plan.commit_of(repository, commit) if commit else "" for name, commit in named.items()}
    name = options.get("tip", "HEAD")
    main_line = {"tip_name": name, "tip": proof_plan.commit_of(repository, name)}
    found = {"command": command, "checks": checks, "pairs": pairs, "good": good, "more": 0, **main_line, **commits}
    found["carry"] = sorted(set(options.get("carry", [])))
    return json.loads(json.dumps(found))


def same_question(stored, asked):
    """Where the main line stands today, and versions that were added later, do not make it another question."""
    left = ("tip", "more")
    return {name: value for name, value in stored.items() if name not in left} == {name: value for name, value in asked.items() if name not in left}


def table_line(place, row, answer, took):
    fields = (place, row.check, row.where, row.fault, row.commit, row.tree, row.carried, row.repeat, *answer, took)
    return "\t".join(map(str, fields)) + "\n"


def lines_there(path, rows):
    """How many runs have their line. A half line of a program that was stopped is cut away."""
    if not path.is_file():
        path.write_text(HEAD, "utf-8")
        return 0
    text = path.read_text("utf-8")
    whole = text[: text.rfind("\n") + 1]
    if not whole:
        path.write_text(HEAD, "utf-8")
        return 0
    lines = whole.splitlines()
    fits = lines[0] + "\n" == HEAD and len(lines) - 1 <= len(rows)
    for place, line in enumerate(lines[1:], 1):
        wanted = table_line(place, rows[place - 1], ("",), "").split("\t")[:8] if fits else []
        fits = fits and line.split("\t")[:8] == wanted and line.count("\t") == FIELDS - 1
    if not fits:
        raise InputError(f"{path}: these lines do not belong to the plan beside them")
    os.truncate(path, len(whole.encode()))
    return len(lines) - 1


def work(folder, store, question, rows, copies, seconds):
    """Makes the runs that have no line yet, one after the other."""
    commands = {name: command for name, command in question["checks"]}
    done = lines_there(folder / "table.tsv", rows)
    if done:
        print(f"checkproof: goes on, {done} of {len(rows)} runs are there", file=sys.stderr)
    running = folder / "running"
    proof_run.end_left_over(running)
    standing = proof_run.Copies(store, folder, copies)
    with open(folder / "table.tsv", "a", encoding="utf-8") as table:
        for place, row in enumerate(rows[done:], done + 1):
            answer, took = proof_run.run(commands[row.check], row, standing.of(row.code), folder / "outputs" / str(place), seconds, running)
            table.write(table_line(place, row, answer, took))
            table.flush()
            os.fsync(table.fileno())
    standing.remove_all()


def verdict(broken, repaired):
    """What one check did with one repair, from all words it said on the two trees."""
    if "red" in repaired:
        return "blocked a good repair"
    if broken == {"red"} and repaired == {"green"}:
        return "caught"
    return "not caught" if broken | repaired <= QUIET_WORDS else "no answer"


def summary(path):
    """One or two lines for each check, from the table alone."""
    said, good, spent = collections.defaultdict(lambda: collections.defaultdict(set)), collections.defaultdict(collections.Counter), collections.Counter()
    for line in path.read_text("utf-8").splitlines()[1:]:
        fields = line.split("\t")
        check, where, fault, word = fields[1], fields[2], fields[3], fields[11]
        spent[check] += int(fields[12])
        good[check][word] += where == proof_plan.GOOD
        if where in (proof_plan.BROKEN, proof_plan.REPAIRED):
            said[check, fault][where].add(word)
    lines = []
    for check in sorted(spent):
        found = collections.Counter(verdict(words[proof_plan.BROKEN], words[proof_plan.REPAIRED]) for (name, _), words in said.items() if name == check)
        if found:
            lines.append(f"{check}: " + ", ".join(f"{found[word]} {word}" for word in ("caught", "not caught", "blocked a good repair", "no answer")))
        if good[check].total():
            words = ", ".join(f"{count} {word}" for word, count in sorted(good[check].items()) if count)
            lines.append(f"{check}: {good[check].total()} good versions: {words}")
        lines.append(f"{check}: {spent[check] // 1000} seconds")
    return lines


def longer(store, question, rows, count):
    """The question with count more good versions. They are older than all it has."""
    if not question["good"]:
        raise InputError("this question has no good versions")
    question["more"] += count
    first = [row for row in rows if row.where != proof_plan.GOOD]
    return first + proof_plan.good_rows(store, question, number(str(question["good"] + question["more"]), MOST_VERSIONS))


def prepare(folder, command, plain, options):
    """(store, question, rows) of this folder: the stored ones, else new ones."""
    plan, repository = folder / "plan.json", pathlib.Path(options.get("repo", ".")).resolve()
    if command == "more":
        question, rows = proof_plan.load(plan)
        store = proof_plan.Store(repository, folder / "store")
        rows = longer(store, question, rows, number(plain[0], MOST_VERSIONS))
        proof_plan.save(plan, question, rows)
        return store, question, rows
    asked = question_of(command, plain, options, repository)
    if plan.is_file():
        question, rows = proof_plan.load(plan)
        if not same_question(question, asked):
            raise InputError(f"{folder}: another question was asked here")
        return proof_plan.Store(repository, folder / "store"), question, rows
    store = proof_plan.Store(repository, folder / "store")
    rows = proof_plan.all_rows(store, asked)
    proof_plan.save(plan, asked, rows)
    return store, asked, rows


def split_options(words):
    """(the plain words, {option: value}). --carry may stand more than once."""
    plain, options, words = [], {}, list(words)
    while words:
        word = words.pop(0)
        if not word.startswith("--"):
            plain.append(word)
        elif word[2:] not in ALWAYS | OWN["new"] or not words or (word[2:] in options and word != "--carry"):
            raise InputError(f"usage: {word} is not known, has no value or stands twice")
        elif word == "--carry":
            options.setdefault("carry", []).append(words.pop(0))
        else:
            options[word[2:]] = words.pop(0)
    return plain, options


def main(words):
    plain, options = split_options(words)
    command = plain[0] if plain else ""
    if {"pairs": 3, "good": 3, "new": 3, "more": 2}.get(command) != len(plain) or "out" not in options:
        raise InputError("usage: " + __doc__.splitlines()[0])
    foreign = sorted(options.keys() - ALWAYS - OWN[command])
    if foreign:
        raise InputError(f"usage: --{foreign[0]} does not belong to {command}")
    copies = number(options.get("copies", "2"), 100)
    seconds = number(options.get("seconds", "3600"), 86400)
    folder = pathlib.Path(options["out"]).resolve()
    folder.mkdir(parents=True, exist_ok=True)
    names = os.listdir(folder)
    if names and "lock" not in names:
        raise InputError(f"{folder}: it is not empty, and nothing of ours")
    with open(folder / "lock", "w", encoding="utf-8") as lock:
        try:
            fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
        except OSError as error:
            raise InputError(f"{folder}: another run works here") from error
        store, question, rows = prepare(folder, command, plain[1:], options)
        work(folder, store, question, rows, copies, seconds)
        lines = summary(folder / "table.tsv")
    print("\n".join(lines))
    return 1 if f"\t{proof_run.FAILED}\t" in (folder / "table.tsv").read_text("utf-8") else 0


def stopped(name, _frame):
    """Leaves in the usual way, so that the command that runs now is ended."""
    sys.exit(128 + name)


if __name__ == "__main__":
    signal.signal(signal.SIGTERM, stopped)
    try:
        sys.exit(main(sys.argv[1:]))
    except (InputError, OSError) as error:
        print(f"checkproof: {error}", file=sys.stderr)
        sys.exit(2)
