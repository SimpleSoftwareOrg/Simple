"""Runs one command on one tree and reads what it said. Its exit code is never asked."""

import collections
import contextlib
import os
import pathlib
import re
import shutil
import signal
import subprocess
import tempfile
import time

from proof_plan import InputError, git

FAILED = "machine failed"
WORDS = ("red", "green", "left out", "did not build", FAILED, "nothing to judge")
MOST_BYTES = 16 * 1024 * 1024
STOPS = (signal.SIGTERM, signal.SIGINT)
MOST_WAIT = 10.0
BOOT = pathlib.Path("/proc/sys/kernel/random/boot_id")
DIGEST, NUMBER = re.compile("-|[0-9a-f]{64}"), re.compile("[0-9]{1,18}")

Answer = collections.namedtuple("Answer", "version key findings said")
NOTHING_READ = Answer("-", "-", "0", FAILED)


def answer_of(fields):
    """The answer in one line 'check' of tools/checkrows, or None when the line does not have its form."""
    if len(fields) != 10:
        return None
    answer = Answer(fields[2], fields[3], fields[7], fields[8])
    fits = DIGEST.fullmatch(answer.version) and DIGEST.fullmatch(answer.key) and NUMBER.fullmatch(answer.findings) and answer.said in WORDS
    red, counted = answer.said == "red", answer.findings.strip("0") != ""
    return answer if fits and red == counted == (answer.key != "-") else None


def said_by(text, check):
    """The one answer about this check in the whole blocks of tools/checkrows. None, a half one or two: nothing a reader knows."""
    block, found = None, []
    for line in text.splitlines():
        fields = line.split("\t")
        if fields[0] == "question":
            block = []
        elif fields[0] == "check" and block is not None:
            block.append(fields)
        elif fields[0] == "end" and block is not None:
            found += [answer_of(row) for row in block if row[1:2] == [check]] if fields[1:2] == [str(len(block))] else []
            block = None
    return found[0] if len(found) == 1 and found[0] else NOTHING_READ


class Copies:
    """The trees that stand on the disk now. Only what is written in made.tsv was made here, and only that is removed."""

    def __init__(self, store, folder, most):
        self.store, self.trees, self.made, self.most, self.standing = store, folder / "trees", folder / "made.tsv", most, []
        self.trees.mkdir(exist_ok=True)
        names = self.made.read_text("utf-8").split() if self.made.is_file() else []
        for name in names:
            self.remove(self.trees / pathlib.Path(name).name)

    def of(self, code):
        """The folder with this commit; a new one when none stands."""
        for known, path in self.standing:
            if known == code:
                return path
        while len(self.standing) >= self.most:
            self.remove(self.standing.pop(0)[1])
        path = pathlib.Path(tempfile.mkdtemp(prefix="tree-", dir=self.trees))
        with open(self.made, "a", encoding="utf-8") as file:
            file.write(path.name + "\n")
        git(self.store.folder, "worktree", "add", "--quiet", "--force", "--detach", str(path), code)
        self.standing.append((code, path))
        return path

    def remove(self, path):
        if not path.is_dir() or path.is_symlink():
            return
        try:
            shutil.rmtree(path)
        except OSError as error:
            raise InputError(f"{path}: cannot be removed ({type(error).__name__})") from error
        git(self.store.folder, "worktree", "prune")

    def remove_all(self):
        while self.standing:
            self.remove(self.standing.pop()[1])


def environment(row, folder):
    """What a command is told. It is not told whether the tree is the broken one."""
    env = {name: value for name, value in os.environ.items() if not name.startswith("GIT_")}
    return env | {"CHECKPROOF_CHECK": row.check, "CHECKPROOF_COMMIT": row.commit, "CHECKPROOF_TEST": row.test, "CHECKPROOF_OUT": str(folder)}


def read_answer(path, check):
    with open(path, "rb") as file:
        data = file.read(MOST_BYTES + 1)
    return said_by(data.decode("utf-8", "replace"), check) if len(data) <= MOST_BYTES else NOTHING_READ


def process(name):
    """(state, session, start) of a process, or None when there is none."""
    try:
        fields = pathlib.Path("/proc", name, "stat").read_text("utf-8", "replace").rpartition(")")[2].split()
    except OSError:
        return None
    return fields[0], fields[3], fields[19]


def mark_of(leader):
    """The number of a process with its start and that of the machine: no later process has the same. Empty when there is none."""
    found = process(leader)
    return f"{leader} {found[2]} {BOOT.read_text('utf-8').strip()}\n" if found else ""


def living(session):
    found = ((name, process(name)) for name in os.listdir("/proc") if name.isdigit())
    return [int(name) for name, seen in found if seen and seen[1] == session and seen[0] not in "ZX"]


def end_session(session):
    """Kills all that a command started, also what 'timeout' put into a group of its own, and waits until nothing of it runs."""
    limit = time.monotonic() + MOST_WAIT
    while left := living(session):
        if time.monotonic() > limit:
            raise InputError(f"process {left[0]} of a command does not end")
        for name in left:
            with contextlib.suppress(ProcessLookupError):
                os.kill(name, signal.SIGKILL)
        time.sleep(0.01)


def end_left_over(running):
    """Ends the command of a program that was killed itself. Its number alone is not enough: another process may have it by now."""
    if running.is_file():
        mark = running.read_text("utf-8", "replace")
        leader = mark.partition(" ")[0]
        if leader.isdigit() and mark == mark_of(leader):
            end_session(leader)
        running.unlink()


def start(command, running, **more):
    """The command as the leader of a new session. It is written down before its first step, and no stop comes in between."""

    def announce():
        running.write_text(mark_of(str(os.getpid())), "utf-8")
        signal.pthread_sigmask(signal.SIG_UNBLOCK, STOPS)

    signal.pthread_sigmask(signal.SIG_BLOCK, STOPS)
    try:
        return subprocess.Popen(["bash", "-c", command], start_new_session=True, preexec_fn=announce, **more)
    except subprocess.SubprocessError as error:
        raise InputError(f"{running}: cannot be written") from error


def run(command, row, tree, folder, seconds, running):
    """(what it said, milliseconds). Its two streams stay in folder, for whoever looks at the run."""
    shutil.rmtree(folder, ignore_errors=True)
    folder.mkdir(parents=True)
    out, began, late = folder / "stdout", time.monotonic(), False
    with open(out, "wb") as said, open(folder / "stderr", "wb") as told:
        streams = {"stdin": subprocess.DEVNULL, "stdout": said, "stderr": told}
        child = start(command, running, cwd=tree, env=environment(row, folder), **streams)
        try:
            signal.pthread_sigmask(signal.SIG_UNBLOCK, STOPS)
            child.wait(seconds)
        except subprocess.TimeoutExpired:
            late = True
        finally:
            if child.poll() is None:
                end_session(str(child.pid))
                child.wait()
            running.unlink()
    took = int((time.monotonic() - began) * 1000)
    return NOTHING_READ if late else read_answer(out, row.check), took
