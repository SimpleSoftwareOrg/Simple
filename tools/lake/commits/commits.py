"""commits.py CONFIG: every commit of a branch as a thing for the text index and as a row for a table.

Reads local repositories with git and changes nothing in them. README.md has the words of CONFIG, the columns, what counts as a
ticket or a pull request, and the exit codes.
"""

import collections
import contextlib
import fcntl
import itertools
import json
import os
import re
import stat
import subprocess
import sys
import time
import urllib.parse

DONE, USAGE, CONFIG, STATE, SOURCE, BUSY = 0, 1, 2, 3, 4, 7
SECONDS = 600
TITLE_MOST, TEXT_MOST = 200, 1024 * 1024
TICKETS_MOST = 8
SHORT = 12
LAST_SECOND = 253402300799
GITHUB = b"noreply@github.com"
PROJECT = re.compile(r"[A-Za-z0-9_-][A-Za-z0-9_.-]{0,63}")
BRANCH = re.compile(r"[A-Za-z0-9_][A-Za-z0-9_./-]*")
DIGEST = re.compile(rb"[0-9a-f]{40}|[0-9a-f]{64}")
COUNTS = re.compile(rb"\n?([0-9]+|-)\t([0-9]+|-)\t(.*)", re.DOTALL)
LINE_SIGNS = re.compile("[\x00-\x1f\x7f\x85\u2028\u2029]")
TRAILER = re.compile(r"(?:[a-z0-9-]+-by|cc|change-id|[a-z]+-session):", re.IGNORECASE)
WORD = re.compile(r"[^\s<>()]+")
ADDRESS = re.compile(r"[^@]@+[^@.][^@]*\.[^@.]")
TICKET = re.compile(r"\b(?:closes|fixes|part of):?\s+#([0-9]{1,9})\b", re.IGNORECASE)
MERGED = re.compile(r"Merge pull request #([0-9]{1,9}) from [^/\s]+/")
SQUASHED = re.compile(r"\(#([0-9]{1,9})\)$")
REVERTS = re.compile(rb"[Rr]everts commit ([0-9a-f]{12,64})\b")
FIELDS = "%H%x00%ct%x00%P%x00%an%x00%ae%x00%ce%x00%B%x00"
COLUMNS = ("project", "digest", "time_ms", "pull", "tickets", "files", "added", "removed", "folders", "merge")
CONFIGURED = ("log.showSignature=false", "log.showRoot=true", "core.fsmonitor=false", "core.hooksPath=/dev/null")
PLAIN = ("--no-ext-diff", "--no-textconv", "--no-notes", "--no-color", "--no-mailmap", "--encoding=UTF-8")
CLOSED_ENVIRONMENT = {"GIT_CONFIG_GLOBAL": "/dev/null", "GIT_CONFIG_NOSYSTEM": "1", "GIT_NO_LAZY_FETCH": "1", "GIT_NO_REPLACE_OBJECTS": "1",
                      "GIT_OPTIONAL_LOCKS": "0", "GIT_TERMINAL_PROMPT": "0", "LC_ALL": "C"}

Project = collections.namedtuple("Project", "name repository branch")
Commit = collections.namedtuple("Commit", "digest time_ms parents author address committer message changes")


class Stop(Exception):
    """This project, or the whole run, ends here with an exit code and a message."""

    def __init__(self, code, message):
        super().__init__(message)
        self.code = code


def say(message):
    print("commits: " + message, file=sys.stderr)


def read_line(words, projects, line):
    word, rest = line.split(None, 1)
    if word == "out" and word not in words:
        words[word] = os.path.expanduser(rest.strip())
        return
    name, rest = rest.split(None, 1)
    folder, branch = rest.rsplit(None, 1)
    if word != "project" or not PROJECT.fullmatch(name) or name == "lock" or not BRANCH.fullmatch(branch) or ".." in branch:
        raise ValueError
    if name in [project.name for project in projects]:
        raise ValueError
    projects.append(Project(name, os.path.abspath(os.path.expanduser(folder)), branch))


def read_config(path):
    words, projects, number = {}, [], 0
    try:
        with open(path, encoding="utf-8") as stream:
            for number, line in enumerate(stream, 1):
                if line.strip() and not line.startswith("#"):
                    read_line(words, projects, line)
    except (OSError, UnicodeDecodeError):
        raise Stop(CONFIG, "the configuration cannot be read") from None
    except ValueError:
        raise Stop(CONFIG, "configuration line %d is wrong" % number) from None
    if not words or not projects:
        raise Stop(CONFIG, "the configuration needs one line `out` and at least one line `project`")
    return words, projects


def ask(project, *arguments):
    """The exit code and the output of git, with nothing of the repository's own programs and nobody's settings."""
    settings = [part for setting in CONFIGURED for part in ("-c", setting)]
    kept = {name: value for name, value in os.environ.items() if not name.startswith("GIT_")}
    try:
        done = subprocess.run(["git", "--no-pager", *settings, "-C", project.repository, *arguments], stdin=subprocess.DEVNULL,
                              stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, env={**kept, **CLOSED_ENVIRONMENT}, timeout=SECONDS,
                              check=False)
    except (OSError, subprocess.TimeoutExpired):
        raise Stop(SOURCE, "git did not run to its end") from None
    return done.returncode, done.stdout


def need(project, *arguments):
    code, output = ask(project, *arguments)
    if code != 0:
        raise Stop(SOURCE, "the repository or the branch cannot be read")
    return output


def tip_of(project):
    return need(project, "rev-parse", "--verify", "--quiet", "--end-of-options", project.branch + "^{commit}").decode().strip()


def changes_of(parts):
    """(added, removed, paths) for each file of one commit; a renamed file has an empty path, and its two names follow."""
    while parts and (parts[0] == b"" or COUNTS.fullmatch(parts[0])):
        found = COUNTS.fullmatch(parts.popleft())
        if found:
            paths = [found[3]] if found[3] else [parts.popleft(), parts.popleft()]
            yield *(0 if count == b"-" else int(count) for count in found.group(1, 2)), paths


def time_of(seconds):
    """Milliseconds; empty when git knows no time or the calendar has no such year."""
    return 1000 * int(seconds) if seconds.isdigit() and int(seconds) <= LAST_SECOND else ""


def read_commits(project, wanted):
    output = need(project, "log", "-z", "--topo-order", "--numstat", "-M", "--no-relative", "--diff-merges=off", *PLAIN,
                  "--format=" + FIELDS, "--end-of-options", wanted, "--")
    parts = collections.deque(output.split(b"\0"))
    while len(parts) > 1:
        head = [parts.popleft() for _ in range(7)]
        if not DIGEST.fullmatch(head[0]):
            raise Stop(SOURCE, "git gave an answer that is not understood")
        message = head[6].decode("utf-8", "replace")
        yield Commit(head[0].decode(), time_of(head[1]), head[2].split(), *head[3:6], message, list(changes_of(parts)))


def replaced_by(project, tip):
    """Which commit was taken back by which, by their first 12 digits. A commit that was taken back itself takes nothing back."""
    output = need(project, "log", "-z", "--topo-order", "-i", "--grep=reverts commit", *PLAIN, "--format=%H%x00%B", tip, "--")
    parts, found = output.split(b"\0"), {}
    for digest, message in zip(parts[::2], parts[1::2]):
        for old in REVERTS.findall(message) if digest[:SHORT].decode() not in found else ():
            found.setdefault(old[:SHORT].decode(), digest[:SHORT].decode())
    return found


def tail(address):
    """Owner and repository, the last two parts of an address."""
    return re.split(r"[:/]", re.sub(r"(?:\.git)?/*$", "", address))[-2:]


def address_of(project):
    """The address the branch is fetched from; empty for a branch of the repository itself."""
    remote = project.branch.split("/")[0] if "/" in project.branch else ""
    return ask(project, "config", "--get", "remote.%s.url" % remote)[1].decode("utf-8", "replace").strip() if remote else ""


def fetched_ms(project, address):
    """When the branch was last brought here: the later of its last change and of a last fetch that found the commit it has here now,
    or else the time of its newest commit. The commit is looked up before the file of the fetch is read."""
    times = [int(when) for when in re.findall(rb"@\{([0-9]+)\}", ask(project, "log", "-g", "-1", "--date=unix", "--format=%gd",
                                                                    project.branch, "--")[1])]
    path = os.path.join(project.repository, need(project, "rev-parse", "--git-path", "FETCH_HEAD").decode().strip())
    wanted = re.compile(r"%s\t(?:not-for-merge)?\tbranch '%s' of (.+)" % (tip_of(project), re.escape(project.branch.partition("/")[2])))
    with contextlib.suppress(FileNotFoundError):
        with open(path, encoding="utf-8", errors="replace") as stream:
            if address and any(tail(found[1]) == tail(address) for found in map(wanted.match, stream) if found):
                times.append(int(os.fstat(stream.fileno()).st_mtime))
    return 1000 * max(times) if times else time_of(need(project, "log", "-1", "--format=%ct", project.branch, "--").strip()) or 0


def pull_of(commit, title):
    """The pull request of a commit. (#7) at the end of a title made elsewhere than on GitHub is mostly a ticket, so it is none."""
    found = MERGED.match(title) or (SQUASHED.search(title) if commit.committer == GITHUB else None)
    return found[1] if found else ""


def cut(text, most):
    return text.encode("utf-8")[:most].decode("utf-8", "ignore")


def without_address(word):
    """Looked at word by word: one pattern for the whole address takes hours for a long line without a sign @."""
    return "[address]" if ADDRESS.search(word[0]) else word[0]


def reason_of(message):
    """The message without trailers, mail addresses and the account in the title of a merge."""
    lines = [line for line in message.split("\n") if not TRAILER.match(line)]
    text = WORD.sub(without_address, "\n".join(lines).rstrip())
    return MERGED.sub(lambda found: "Merge pull request #%s from " % found[1], text, count=1)


def thing_of(project, commit, address):
    text, title = reason_of(commit.message), commit.message.partition("\n")[0]
    pull, bot = pull_of(commit, title), commit.author.endswith(b"[bot]") or b"[bot]@" in commit.address
    row = {"id": "%s@%s" % (project.name, commit.digest[:SHORT]), "kind": "commit", "project": project.name,
           "title": cut(LINE_SIGNS.sub(" ", text.partition("\n")[0]), TITLE_MOST) or "(no message)"}
    if commit.time_ms != "":
        row["time_ms"] = commit.time_ms
    if pull and re.search(r"(?:^|[/@])github\.com[:/]", address):
        row["link"] = "https://github.com/%s/%s/pull/%s" % (*tail(address), pull)
    return {**row, "author": "program" if bot else "agent", "text": text}


def folders_of(commit):
    paths = [path for _, _, paths in commit.changes for path in paths]
    folders = {b"/".join(path.split(b"/")[:-1][:2]) or b"." for path in paths}
    return ",".join(sorted(urllib.parse.quote(folder, safe="/") for folder in folders))


def row_of(project, commit):
    title = commit.message.partition("\n")[0]
    tickets = list(dict.fromkeys(TICKET.findall(commit.message)))[:TICKETS_MOST]
    return (project.name, commit.digest, commit.time_ms, pull_of(commit, title), ",".join(tickets), len(commit.changes),
            sum(added for added, _, _ in commit.changes), sum(removed for _, removed, _ in commit.changes), folders_of(commit),
            int(len(commit.parents) > 1))


def sync(path):
    file = os.open(path, os.O_RDONLY | os.O_CLOEXEC)
    try:
        os.fsync(file)
    finally:
        os.close(file)


def put(path, content):
    """Whether the file was written; it has the old or the new content at every moment."""
    with contextlib.suppress(FileNotFoundError):
        with open(path, "rb") as stream:
            if stream.read() == content:
                return False
    with open(path + ".new", "wb") as stream:
        stream.write(content)
        stream.flush()
        os.fsync(stream.fileno())
    os.replace(path + ".new", path)
    sync(os.path.dirname(path))
    return True


def month_of(time_ms):
    return time.strftime("%Y-%m", time.gmtime(int(time_ms) // 1000)) if time_ms != "" else "unknown"


class Folder:
    """The files of one project: for each month one of things and one of rows, both ordered by time and digest."""

    def __init__(self, out, project):
        self.path = os.path.join(out, project.name)
        os.makedirs(self.path, exist_ok=True)
        self.things, self.rows, self.written = {}, {}, 0

    def inside(self, name):
        return os.path.join(self.path, name)

    def names(self, ending):
        return sorted(name for name in os.listdir(self.path) if name.endswith(ending))

    def last(self):
        try:
            with open(self.inside("last.json"), "rb") as stream:
                return json.loads(stream.read())["last"]
        except (FileNotFoundError, ValueError, KeyError):
            return None

    def load(self):
        for name in self.names(".things.jsonl"):
            with open(self.inside(name), "rb") as stream:
                self.things.update((row["id"], row) for row in map(json.loads, stream))
        for name in self.names(".commits.tsv"):
            with open(self.inside(name), encoding="utf-8", newline="\n") as stream:
                self.rows.update((row[1], row) for row in (line.rstrip("\n").split("\t") for line in itertools.islice(stream, 1, None)))

    def contents(self):
        """The whole content of each file by its name."""
        found = collections.defaultdict(list)
        for row in sorted(self.things.values(), key=lambda row: (row.get("time_ms", -1), row["id"])):
            line = json.dumps(row, ensure_ascii=False, separators=(",", ":")).encode("utf-8")
            found[month_of(row.get("time_ms", "")) + ".things.jsonl"].append(line)
        for row in sorted(self.rows.values(), key=lambda row: (-1 if row[2] == "" else int(row[2]), row[1])):
            lines = found[month_of(row[2]) + ".commits.tsv"]
            lines += ([] if lines else ["\t".join(COLUMNS).encode()]) + ["\t".join(map(str, row)).encode()]
        return {name: b"\n".join(lines) + b"\n" for name, lines in found.items()}

    def write(self):
        found = self.contents()
        self.written += sum(put(self.inside(name), content) for name, content in sorted(found.items()))
        for name in self.names(".things.jsonl") + self.names(".commits.tsv"):
            if name not in found:
                os.unlink(self.inside(name))


def mark(project, things, taken_back):
    """Writes into each thing which commit took it back, or takes that word out again."""
    for name, row in things.items():
        text, newer = row.pop("text"), taken_back.get(name[-SHORT:])
        row.pop("state", None), row.pop("replaced_by", None)
        if newer:
            row.update({"state": "replaced", "replaced_by": "%s@%s" % (project.name, newer)})
        row["text"] = text


def read_project(out, project):
    if need(project, "rev-parse", "--is-shallow-repository").strip() != b"false":
        raise Stop(SOURCE, "the repository is a shallow copy; fetch it whole")
    address = address_of(project)
    fetched = fetched_ms(project, address)
    tip, folder, refused = tip_of(project), Folder(out, project), 0
    last = folder.last()
    follows = last is not None and ask(project, "merge-base", "--is-ancestor", last, tip)[0] == 0
    if follows:
        folder.load()
    elif last is not None:
        say("%s: the branch was written anew, so everything is read again" % project.name)
    for commit in read_commits(project, "%s..%s" % (last, tip) if follows else tip):
        thing = thing_of(project, commit, address)
        if len(thing["text"].encode("utf-8")) <= TEXT_MOST:
            folder.things[thing["id"]] = thing
        else:
            refused += 1
        folder.rows[commit.digest] = row_of(project, commit)
    mark(project, folder.things, replaced_by(project, tip))
    folder.write()
    put(folder.inside("last.json"), json.dumps({"last": tip}).encode() + b"\n")
    about = {"source": "commits-" + project.name, "read_ms": fetched}
    put(folder.inside("about.json"), json.dumps(about).encode() + b"\n")
    print("%s: %d commits, %d files written, %d refused" % (project.name, len(folder.rows), folder.written, refused))


@contextlib.contextmanager
def open_folder(path):
    """Makes the folder when it is missing, and holds its lock."""
    os.umask(0o077)
    os.makedirs(path, mode=0o700, exist_ok=True)
    if stat.S_IMODE(os.stat(path).st_mode) != 0o700:
        raise Stop(STATE, "the folder of the things must have mode 0700")
    with open(os.path.join(path, "lock"), "ab") as lock:
        try:
            fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
        except OSError:
            raise Stop(BUSY, "another run is at work; nothing is changed") from None
        yield


def run(path):
    words, projects = read_config(path)
    code = DONE
    with open_folder(words["out"]):
        for project in projects:
            try:
                read_project(words["out"], project)
            except Stop as stop:
                say("%s: %s" % (project.name, stop))
                code = code or stop.code
    return code


def main(arguments):
    if len(arguments) != 1:
        say("commits.py CONFIG")
        return USAGE
    try:
        return run(arguments[0])
    except Stop as stop:
        say(str(stop))
        return stop.code
    except OSError:
        say("the folder of the things cannot be used")
        return STATE


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
