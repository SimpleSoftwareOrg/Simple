"""exam.py digest TASKS: the digest over all tasks.
exam.py check REPOSITORY TASKS CONFIG: for each task the real commit must pass and the empty answer must fail.
exam.py run REPOSITORY TASKS CONFIG ROWS: checks the tasks, lets an agent do each one in each arm, and adds a row for each to ROWS.
exam.py report ROWS: one row for each model and arm, and the comparison of each two arms.

README.md has the words of a task and of CONFIG, the rows and the exit codes.
"""

import contextlib
import fcntl
import hashlib
import itertools
import math
import os
import pathlib
import re
import shlex
import shutil
import signal
import subprocess
import sys
import tempfile
import time

DONE, USAGE, WORDS, INVALID, SOURCE, NO_TURN, BUSY = 0, 1, 2, 3, 4, 5, 7
NO_TURN_CODE = 75
TEST_SECONDS = 900
EMPTY_FILE = "e69de29bb2d1d6434b8b29ae775ad8c2e48c5391"
MARK = "words"
COMMANDS = ("run", "agent")
PATH = r"(?!(?:.*/)?\.\.?(?:/|$))[A-Za-z0-9_.-]{1,64}(?:/[A-Za-z0-9_.-]{1,64}){0,15}"
NAME = r"[A-Za-z0-9][A-Za-z0-9_./-]{0,63}"
SHORT = r"[a-z0-9][a-z0-9-]{0,31}"
TEXT = r"[^\0\r]{1,500}"
JOBS = "analyst|designer|critic|coder|reader|investigator|clerk|lead|answerer"
TASK = {"commit": (r"[0-9a-f]{40}", 1, 1), "take": (PATH, 0, 8), "keep": (PATH, 0, 8), "break": (PATH, 0, 1),
        "old": (TEXT, 0, 1), "new": (r"[^\0\r]{0,500}", 0, 1), "hidden": (PATH, 1, 16), "may": (PATH, 1, 8), "run": (TEXT, 1, 1),
        "pass": (r"[A-Za-z0-9_./-]{1,100}", 1, 32), "minutes": (r"[1-9][0-9]{0,2}", 1, 1), "level": ("easy|middle|hard", 1, 1),
        "why": (TEXT, 1, 1)}
CONFIG = {"work": (r"/.{1,400}", 1, 1), "link": (r"[A-Za-z0-9_-]{1,64} /.{1,400}", 0, 8), "environment": (r"[A-Za-z_][A-Za-z0-9_]{0,63}", 0, 16)}
AGENT = {"job": (JOBS, 1, 1), "vendor": ("anthropic|google|opencode", 1, 1), "program": ("claude|agy|opencode", 1, 1),
         "model": (NAME, 1, 1), "effort": ("not-set|low|medium|high|higher|most", 1, 1), "arm": (SHORT + r"(?: /.{1,400})?", 1, 4),
         "rounds": (r"[1-9]", 1, 1), "agent": (TEXT, 1, 1)}
NUMBER = r"0|[1-9][0-9]{0,14}"
SAME = ("digest", "job", "vendor", "program", "model", "effort")
RUN = {"digest": r"[0-9a-f]{64}", "job": JOBS, "vendor": AGENT["vendor"][0], "program": AGENT["program"][0], "model": NAME, "effort": AGENT["effort"][0],
       "arm": SHORT, "task": SHORT, "round": r"[1-9]", "rounds": r"[1-9]", "of": r"[1-9][0-9]{0,2}", "right": r"[01]",
       "end": "done|stopped|failed", "seconds": NUMBER, "tokens": NUMBER + "|-", "price": NUMBER + "|-"}


class Stop(Exception):
    def __init__(self, code, text):
        super().__init__(text)
        self.code = code


def can_start(command):
    """Is there a first word, and does every quote end."""
    try:
        return bool(shlex.split(command))
    except ValueError:
        return False


def read_words(lines, table, where):
    """{word: [values]} from lines `WORD VALUE`; a value keeps its blanks, because a line of a program begins with some."""
    found = {word: [] for word in table}
    for number, line in enumerate(lines, 1):
        word, _, value = line.partition(" ")
        if line.strip() == "" or line.startswith("#"):
            continue
        if word not in table or not re.fullmatch(table[word][0], value) or (word in COMMANDS and not can_start(value)):
            raise Stop(WORDS, "%s line %d is wrong" % (where, number))
        found[word].append(value)
    for word, (_, least, most) in table.items():
        if not least <= len(found[word]) <= most:
            raise Stop(WORDS, "%s: %d to %d lines `%s` are wanted, %d are there" % (where, least, most, word, len(found[word])))
    return found


def read_text(path):
    try:
        return path.read_bytes().decode("utf-8")
    except (OSError, UnicodeDecodeError):
        raise Stop(WORDS, "%s cannot be read" % path.name) from None


def read_task(name, text):
    head, _, words = text.partition("\n" + MARK + "\n")
    task = read_words(head.split("\n"), TASK, name)
    if not len(task["break"]) == len(task["old"]) == len(task["new"]) or not task["take"] + task["break"]:
        raise Stop(WORDS, "%s: `take`, or `break` with `old` and `new`, is missing" % name)
    if words.strip() == "" or task["commit"][0][:7] in words:
        raise Stop(WORDS, "%s: the words of the task are missing or name the commit" % name)
    return {**task, "name": name, "words": words}


def read_tasks(folder):
    """The tasks in the order of their names, and the digest over all of them: each name, length and text counts."""
    files = sorted(pathlib.Path(folder).rglob("*.task"), key=lambda path: path.stem)
    names = [path.stem for path in files]
    if not files or len(files) > 999 or len(set(names)) != len(names) or not all(re.fullmatch(SHORT, name) for name in names):
        raise Stop(WORDS, "the tasks: 1 to 999 files NAME.task are wanted, each name once, of small letters, digits and `-`")
    digest, tasks = hashlib.sha256(b"exam 1\n"), []
    for path in files:
        text = read_text(path)
        digest.update(b"%s %d\n" % (path.stem.encode(), len(text.encode())) + text.encode())
        tasks.append(read_task(path.stem, text))
    return tasks, digest.hexdigest()


def closed(more=()):
    """An environment that names no repository and nobody's settings."""
    names = ("PATH", "HOME", "LANG", *more)
    return {name: os.environ[name] for name in names if name in os.environ}


def ask(repository, *words, **more):
    """The output of git, or nothing when it failed. No settings of a person count, and nothing is fetched."""
    settings = {"GIT_CONFIG_GLOBAL": "/dev/null", "GIT_CONFIG_NOSYSTEM": "1", "GIT_NO_LAZY_FETCH": "1", "GIT_NO_REPLACE_OBJECTS": "1", **more}
    done = subprocess.run(["git", "-C", str(repository), *words], env={**closed(), **settings}, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE,
                          stderr=subprocess.DEVNULL, check=False)
    return done.stdout if done.returncode == 0 else None


def below(path, folders):
    return any(path == folder or path.startswith(folder + "/") for folder in folders)


def files_of(repository, task):
    """{path: (mode, blob)} of the commit, without the modules of others."""
    listing = ask(repository, "ls-tree", "-r", "-z", "--full-tree", task["commit"][0])
    if listing is None:
        raise Stop(SOURCE, "%s: the commit cannot be read" % task["name"])
    files = {}
    for row in listing.decode("utf-8", "surrogateescape").split("\0")[:-1]:
        about, path = row.split("\t", 1)
        mode, kind, blob = about.split(" ")
        if kind == "blob":
            files[path] = (mode, blob)
    for word in ("take", "keep", "break", "hidden", "may"):
        for path in task[word]:
            if not any(below(file, [path]) for file in files):
                raise Stop(INVALID, "%s: `%s %s` is not in the commit" % (task["name"], word, path))
    return files


def gone(task, files):
    """What the agent does not get: the hidden files, the taken folders without what is kept, and the tasks of any exam."""
    return [path for path in files if below(path, task["hidden"]) or path.endswith(".task")
            or (below(path, task["take"]) and not below(path, task["keep"]))]


def write_commit(repository, commit, place):
    """The files of the commit without any history."""
    place.mkdir()
    index = place.with_name(place.name + ".index")
    home = ask(repository, "rev-parse", "--absolute-git-dir")
    more = {"GIT_DIR": (home or b"").decode().strip(), "GIT_WORK_TREE": str(place), "GIT_INDEX_FILE": str(index)}
    if not home or ask(place, "read-tree", commit, **more) is None or ask(place, "checkout-index", "-a", **more) is None:
        raise Stop(SOURCE, "the files of %s cannot be written" % commit[:12])
    index.unlink()


def break_line(task, place):
    for path, old, new in zip(task["break"], task["old"], task["new"]):
        lines = (place / path).read_text(encoding="utf-8").split("\n")
        if lines.count(old) != 1:
            raise Stop(INVALID, "%s: the old line stands %d times in %s" % (task["name"], lines.count(old), path))
        lines[lines.index(old)] = new
        (place / path).write_text("\n".join(lines), encoding="utf-8")


def prepare(repository, task, files, place, links):
    """The copy for the agent: no history, no hidden file, and no other file with the same content as a hidden one."""
    away = set(gone(task, files))
    secret = {files[path][1] for path in files if below(path, task["hidden"])} - {EMPTY_FILE}
    shown = [path for path in files if path not in away and files[path][1] in secret]
    if shown:
        raise Stop(INVALID, "%s: %s has the content of a hidden file" % (task["name"], shown[0]))
    write_commit(repository, task["commit"][0], place)
    for path in away:
        (place / path).unlink()
        for folder in (place / path).parents:
            if folder == place or any(folder.iterdir()):
                break
            folder.rmdir()
    break_line(task, place)
    for name, target in links:
        remove(place / name)
        (place / name).symlink_to(target)


def remove(path):
    if path.is_dir() and not path.is_symlink():
        shutil.rmtree(path)
    else:
        path.unlink(missing_ok=True)


def clear(place, name):
    """Takes away what stands at a path of the copy. A link on the way there goes itself: what it leads to is not ours."""
    *folders, last = name.split("/")
    for folder in folders:
        place = place / folder
        if place.is_symlink():
            place.unlink()
    remove(place / last)


def has_link(root, name):
    for part in name.split("/"):
        root = root / part
        if root.is_symlink():
            return True
    return False


def drop_links(folder):
    for path in [path for path in folder.rglob("*") if path.is_symlink()]:
        path.unlink()


def bring(answer, place, task):
    """Only what the agent was allowed to change comes from its copy: no link, and no file at the place of a hidden one."""
    for name in task["may"]:
        clear(place, name)
        if has_link(answer, name):
            continue
        source = answer / name
        if source.is_dir():
            shutil.copytree(source, place / name, symlinks=True)
            drop_links(place / name)
        elif source.is_file():
            (place / name).parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(source, place / name)
    for name in task["hidden"]:
        clear(place, name)


def put_tests(repository, task, files, place):
    """The hidden files as they are in the commit."""
    for path in files:
        if below(path, task["hidden"]):
            clear(place, path)
            (place / path).parent.mkdir(parents=True, exist_ok=True)
            (place / path).write_bytes(ask(repository, "cat-file", "blob", files[path][1]))
            (place / path).chmod(int(files[path][0], 8) & 0o777)


def call(words, place, seconds, output, environment):
    """(exit code or None when it was stopped, seconds); what it started in its group ends with it."""
    began = time.monotonic()
    with open(output, "wb") as stream:
        try:
            child = subprocess.Popen(words, cwd=place, env=environment, stdin=subprocess.DEVNULL, stdout=stream, stderr=stream,
                                     start_new_session=True)
        except OSError:
            raise Stop(WORDS, "%s does not start" % words[0]) from None
        try:
            code = child.wait(timeout=seconds)
        except subprocess.TimeoutExpired:
            code = None
        finally:
            with contextlib.suppress(ProcessLookupError):
                os.killpg(child.pid, signal.SIGKILL)
            child.wait()
    return code, int(time.monotonic() - began)


def passed(name, output):
    """A test counts only when its name stands in the output, and not as skipped."""
    lines = [line for line in output.split("\n") if re.search(r"(?<![A-Za-z0-9_])%s(?![A-Za-z0-9_])" % re.escape(name), line)]
    return bool(lines) and not any(re.search(r"\bskip(ped)?\b", line, re.IGNORECASE) for line in lines)


def judge(repository, task, files, config, answer, folder):
    """True when the hidden tests pass on the answer, in a new copy."""
    place, output = folder / "judged", folder / "tests.txt"
    prepare(repository, task, files, place, config["links"])
    try:
        if answer:
            bring(answer, place, task)
        put_tests(repository, task, files, place)
    except OSError:
        return False
    code, _ = call(shlex.split(task["run"][0]), place, TEST_SECONDS, output, closed(config["environment"]))
    text = output.read_text(encoding="utf-8", errors="replace")
    return code == 0 and all(passed(name, text) for name in task["pass"])


@contextlib.contextmanager
def room(config):
    with tempfile.TemporaryDirectory(dir=config["work"][0], prefix="exam.") as folder:
        yield pathlib.Path(folder)


def check(repository, tasks, config, out):
    """Every task is tried with the real commit and with an empty answer before any agent costs money."""
    wrong = []
    for task in tasks:
        files = files_of(repository, task)
        with room(config) as folder:
            write_commit(repository, task["commit"][0], folder / "real")
            real = judge(repository, task, files, config, folder / "real", folder)
        with room(config) as folder:
            empty = judge(repository, task, files, config, None, folder)
        out.write("check 1 task=%s real=%d empty=%d %s\n" % (task["name"], real, empty, "valid" if real and not empty else "invalid"))
        wrong += [] if real and not empty else [task["name"]]
    if wrong:
        raise Stop(INVALID, "%d of %d tasks are invalid" % (len(wrong), len(tasks)))


def used(path):
    """What the command wrote about its cost: `tokens=N price=N`. Not known is `-` and never 0. A link or a pipe is not opened."""
    try:
        text = path.read_text(encoding="utf-8") if path.is_file() and not path.is_symlink() else ""
        found = re.fullmatch(r"tokens=(%s|-) price=(%s|-)\n?" % (NUMBER, NUMBER), text)
    except (OSError, UnicodeDecodeError):
        found = None
    return found.groups() if found else ("-", "-")


def one_run(repository, task, config, arm):
    """The fields of a row that only the run itself can tell. The agent can prepare the folder around its copy, so the judge gets a new one."""
    files = files_of(repository, task)
    with room(config) as folder:
        place, brief, use = folder / "copy", folder / "brief.md", folder / "use.txt"
        prepare(repository, task, files, place, config["links"])
        real = os.path.realpath(place)
        brief.write_text(config["arms"][arm] + task["words"], encoding="utf-8")
        words = [word.replace("{brief}", str(brief)).replace("{folder}", str(place)).replace("{use}", str(use))
                 for word in shlex.split(config["agent"][0])]
        code, seconds = call(words, place, 60 * int(task["minutes"][0]), folder / "agent.txt", closed(config["environment"]))
        if code == NO_TURN_CODE:
            raise Stop(NO_TURN, "the agent had no turn (limit or login); no row for %s" % task["name"])
        tokens, price = used(use)
        with room(config) as other:
            right = os.path.realpath(place) == real and judge(repository, task, files, config, place, other)
    end = "stopped" if code is None else "failed" if code else "done"
    return {"right": int(right), "end": end, "seconds": seconds, "tokens": tokens, "price": price}


def row_of(fields):
    return "exam-run 1 " + " ".join("%s=%s" % (name, fields[name]) for name in RUN) + "\n"


def read_rows(text):
    rows, seen = [], set()
    for number, line in enumerate(text.split("\n")[:-1], 1):
        pairs = [word.partition("=") for word in line.split(" ")[2:]]
        fields = {name: value for name, _, value in pairs}
        whole = line.startswith("exam-run 1 ") and [name for name, _, _ in pairs] == list(RUN)
        if not whole or not all(re.fullmatch(pattern, fields[name]) for name, pattern in RUN.items()) or fields["round"] > fields["rounds"]:
            raise Stop(WORDS, "the rows, line %d is wrong" % number)
        key = tuple(fields[name] for name in (*SAME, "arm", "task", "round"))
        if key in seen:
            raise Stop(WORDS, "the rows, line %d stands there twice" % number)
        seen.add(key)
        rows.append(fields)
    if text and not text.endswith("\n"):
        raise Stop(WORDS, "the rows, the last line is not whole")
    return rows


def plan(tasks, config):
    """(round, task, arm) in the order of work; every second time the arms go backwards, so that no arm is always the later one."""
    arms = list(config["arms"])
    pairs = [(turn, task) for turn in range(1, int(config["rounds"][0]) + 1) for task in tasks]
    return [(turn, task, arm) for place, (turn, task) in enumerate(pairs) for arm in (arms[::-1] if place % 2 else arms)]


def run(repository, tasks, digest, config, path, out):
    with contextlib.suppress(FileExistsError), open(path, "x", encoding="utf-8"):
        pass
    same = {"digest": digest, **{name: config[name][0] for name in SAME[1:]}, "of": len(tasks), "rounds": config["rounds"][0]}
    there = {tuple(row[name] for name in (*SAME, "arm", "task", "round")) for row in read_rows(read_text(path))}
    missing = [(turn, task, arm) for turn, task, arm in plan(tasks, config)
               if (*(same[name] for name in SAME), arm, task["name"], str(turn)) not in there]
    if missing:
        check(repository, tasks, config, out)
    for turn, task, arm in missing:
        row = row_of({**same, "arm": arm, "task": task["name"], "round": turn, **one_run(repository, task, config, arm)})
        with open(path, "a", encoding="utf-8") as stream:
            stream.write(row)
            stream.flush()
            os.fsync(stream.fileno())
        out.write(row)


def verdict(first_only, second_only):
    """Is the second arm better: the exact sign test over the pairs that differ, both sides, 5 in 100, in whole numbers."""
    differ = first_only + second_only
    chance = sum(math.comb(differ, count) for count in range(min(first_only, second_only) + 1))
    if 40 * chance > 2 ** differ:
        return "too few"
    return "better" if second_only > first_only else "worse"


def total(rows, name):
    return "-" if any(row[name] == "-" for row in rows) else sum(int(row[name]) for row in rows)


def report(rows, out):
    groups = {}
    for row in rows:
        arms = groups.setdefault(tuple(row[name] for name in SAME), {})
        arms.setdefault(row["arm"], {})[row["task"], row["round"]] = row
    for key, arms in groups.items():
        same = " ".join("%s=%s" % pair for pair in zip(SAME, key))
        rounds = max(int(row["rounds"]) for found in arms.values() for row in found.values())
        for arm, found in arms.items():
            mine = list(found.values())
            wanted = int(mine[0]["of"]) * rounds
            if len(mine) != wanted:
                out.write("not finished %s arm=%s: %d of %d\n" % (same, arm, len(mine), wanted))
                continue
            out.write("exam 1 %s arm=%s right=%d asked=%d seconds=%d tokens=%s price=%s\n" % (
                same, arm, total(mine, "right"), len(mine), total(mine, "seconds"), total(mine, "tokens"), total(mine, "price")))
        for first, second in itertools.combinations(arms, 2):
            pairs = [(arms[first][place]["right"], arms[second][place]["right"]) for place in arms[first] if place in arms[second]]
            counts = [pairs.count(pair) for pair in (("1", "1"), ("1", "0"), ("0", "1"), ("0", "0"))]
            out.write("compare 1 %s first=%s second=%s pairs=%d both=%d first-only=%d second-only=%d neither=%d: %s\n" % (
                same, first, second, len(pairs), *counts, verdict(counts[1], counts[2])))


def read_config(path, table):
    """The configuration of one exam. `check` needs only the first three words; the rest may stand there."""
    config = read_words(read_text(pathlib.Path(path)).split("\n"), table, "the configuration,")
    config["links"] = [line.split(" ", 1) for line in config["link"]]
    if not os.path.isdir(config["work"][0]) or ask(config["work"][0], "rev-parse", "--git-dir") is not None:
        raise Stop(WORDS, "`work` is no folder, or it lies in a repository, whose history the agent would see")
    config["arms"] = {}
    for line in config["arm"]:
        name, _, file = line.partition(" ")
        config["arms"][name] = read_text(pathlib.Path(file)) + "\n" if file else ""
    if len(config["arms"]) != len(config["arm"]):
        raise Stop(WORDS, "an arm stands twice in the configuration")
    return config


def with_agent(needed):
    return {**CONFIG, **{word: (pattern, least if needed else 0, most) for word, (pattern, least, most) in AGENT.items()}}


def work(command, words, out):
    if command == "report":
        report(read_rows(read_text(pathlib.Path(words[0]))), out)
        return
    tasks, digest = read_tasks(words[0] if command == "digest" else words[1])
    if command == "digest":
        out.write(digest + "\n")
        return
    config = read_config(words[2], with_agent(command == "run"))
    with open(os.path.join(config["work"][0], "exam.lock"), "w", encoding="utf-8") as lock:
        try:
            fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
        except BlockingIOError:
            raise Stop(BUSY, "another exam works in this folder") from None
        if command == "check":
            check(words[0], tasks, config, out)
        else:
            run(words[0], tasks, digest, config, pathlib.Path(words[3]), out)


def main(arguments, out=sys.stdout):
    wanted = {"digest": 1, "check": 3, "run": 4, "report": 1}
    if not arguments or wanted.get(arguments[0]) != len(arguments) - 1:
        sys.stderr.write(__doc__)
        return USAGE
    try:
        work(arguments[0], arguments[1:], out)
    except Stop as stop:
        sys.stderr.write("exam: %s\n" % stop)
        return stop.code
    except OSError as error:
        sys.stderr.write("exam: a file cannot be read or written: %s\n" % error.strerror)
        return SOURCE
    return DONE


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
