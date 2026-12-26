"""ticketwords.py CONFIG [--all]: issues, pull requests, comments and reviews as things for the text index.

Reads the ticket system through the program gh and changes nothing there. README.md has the words of CONFIG, the form of a
thing, what is not read and the exit codes.
"""

import calendar
import collections
import contextlib
import fcntl
import json
import os
import re
import stat
import subprocess
import sys
import time

DONE, USAGE, CONFIG, STATE, SOURCE, LIMIT, SIGN_IN, BUSY, NAME = range(9)
PAGE = 100
FILE_TICKETS = 100
OVERLAP_MS = 3600 * 1000
SECONDS = 120
ID_MOST, TITLE_MOST, LINK_MOST, TEXT_MOST = 128, 200, 300, 1024 * 1024
NOT_SIGNED_IN = 4
PROJECT = re.compile(r"[A-Za-z0-9_-][A-Za-z0-9_.-]{0,63}")
REPOSITORY = re.compile(r"[A-Za-z0-9-]{1,39}/[A-Za-z0-9_.-]{1,100}")
LINE_SIGNS = re.compile("[\x00-\x1f\x7f\x85\u2028\u2029]")
INSIDERS = ("OWNER", "MEMBER", "COLLABORATOR")

WORDS = "pageInfo{hasNextPage endCursor} nodes{fullDatabaseId body url createdAt authorAssociation author{__typename}}"
COMMON = """pageInfo{hasNextPage endCursor} nodes{number title body url state createdAt updatedAt authorAssociation
author{__typename} labels(first:100){nodes{name}} comments(first:100){%s}""" % WORDS
ISSUES = """query($owner:String!,$name:String!,$after:String,$since:DateTime){repository(owner:$owner,name:$name){
page:issues(first:100,after:$after,orderBy:{field:CREATED_AT,direction:ASC},filterBy:{since:$since}){%s stateReason
duplicateOf{number repository{nameWithOwner}} closedByPullRequestsReferences(first:10){nodes{number state
repository{nameWithOwner}}}}}}}""" % COMMON
PULLS = """query($owner:String!,$name:String!,$after:String,$order:IssueOrder!){repository(owner:$owner,name:$name){
page:pullRequests(first:100,after:$after,orderBy:$order){%s reviews(first:100){%s}}}}}""" % (COMMON, WORDS)
MORE = """query($owner:String!,$name:String!,$after:String,$number:Int!){repository(owner:$owner,name:$name){
ticket:issueOrPullRequest(number:$number){...on Issue{comments(first:100,after:$after){%s}}
...on PullRequest{%s(first:100,after:$after){%s}}}}}"""
OLDEST_FIRST = {"field": "CREATED_AT", "direction": "ASC"}
NEWEST_CHANGE_FIRST = {"field": "UPDATED_AT", "direction": "DESC"}

Project = collections.namedtuple("Project", "name repository")


class Stop(Exception):
    """This project, or with LIMIT and SIGN_IN the whole run, ends here with an exit code and a message."""

    def __init__(self, code, message):
        super().__init__(message)
        self.code = code


def say(message):
    print("ticketwords: " + message, file=sys.stderr)


def read_line(words, projects, line):
    word, rest = line.split(None, 1)
    if word in ("out", "gh") and word not in words:
        words[word] = os.path.expanduser(rest.strip())
        return
    name, repository = rest.split()
    if word != "project" or not PROJECT.fullmatch(name) or not REPOSITORY.fullmatch(repository):
        raise ValueError
    if name == "lock" or name in [project.name for project in projects]:
        raise ValueError
    projects.append(Project(name, repository))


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
    if len(words) != 2 or not projects:
        raise Stop(CONFIG, "the configuration needs one line `out`, one line `gh` and at least one line `project`")
    return words, projects


def judge(code, answer):
    """Raises Stop when the answer of gh is not a whole one."""
    errors = answer.get("errors") or ([answer] if code != 0 else [])
    if not errors:
        return
    said = " ".join(str(error.get("message")) for error in errors).lower()
    missing = [error.get("path") for error in errors if error.get("type") == "NOT_FOUND"]
    if "rate limit" in said:
        raise Stop(LIMIT, "the limit of calls is used up; the next run goes on from here")
    if answer.get("status") == "401":
        raise Stop(SIGN_IN, "gh is not signed in")
    if ["repository"] in missing:
        raise Stop(NAME, "there is no such repository, or this sign-in may not see it")
    raise Stop(SOURCE, "gh gave no whole answer")


def ask(program, project, query, **variables):
    owner, name = project.repository.split("/")
    body = json.dumps({"query": query, "variables": {"owner": owner, "name": name, **variables}})
    place = {**os.environ, "GH_PROMPT_DISABLED": "1", "GH_NO_UPDATE_NOTIFIER": "1"}
    try:
        done = subprocess.run([program, "api", "graphql", "--input", "-"], input=body.encode(), stdout=subprocess.PIPE,
                              stderr=subprocess.DEVNULL, env=place, timeout=SECONDS, check=False)
        if done.returncode == NOT_SIGNED_IN:
            raise Stop(SIGN_IN, "gh is not signed in")
        answer = json.loads(done.stdout)
        judge(done.returncode, answer)
        found = answer["data"]["repository"]
        if None in found.values():
            raise ValueError
        return found
    except (OSError, subprocess.TimeoutExpired, ValueError, AttributeError, KeyError, TypeError):
        raise Stop(SOURCE, "gh gave no whole answer") from None


def time_ms(text):
    return calendar.timegm(time.strptime(text, "%Y-%m-%dT%H:%M:%SZ")) * 1000


def author_of(node):
    if (node.get("author") or {}).get("__typename") == "Bot":
        return "program"
    return "agent" if node["authorAssociation"] in INSIDERS else "outside"


def cut(text, most):
    return text.encode("utf-8", "surrogatepass")[:most].decode("utf-8", "ignore")


def replacing(project, node):
    """The id of the ticket that took the place of this one, only where the ticket system itself names exactly one."""
    if node["state"] != "CLOSED":
        return None
    twin = node.get("duplicateOf")
    closers = (node.get("closedByPullRequestsReferences") or {}).get("nodes") or []
    if node.get("stateReason") == "DUPLICATE":
        found = [twin] if twin else []
    else:
        found = [closer for closer in closers if closer["state"] == "MERGED"]
    if len(found) != 1 or found[0]["repository"]["nameWithOwner"].lower() != project.repository.lower():
        return None
    return "%s-%d" % (project.name, found[0]["number"])


def words_of(node):
    """The text of a ticket: its whole title when the title had to be cut, its labels, and the body byte for byte."""
    title = LINE_SIGNS.sub(" ", node["title"])
    labels = sorted(LINE_SIGNS.sub(" ", label["name"]) for label in node["labels"]["nodes"])
    first = title + "\n" if cut(title, TITLE_MOST) != title else ""
    return first + ("labels: %s\n" % ", ".join(labels) if labels else "") + (node["body"] or "")


def thing(project, node, **fields):
    row = {"id": fields["id"], "kind": fields["kind"], "project": project.name, "title": fields["title"],
           "time_ms": time_ms(node["createdAt"]), "state": fields.get("state"), "link": node["url"],
           "replaced_by": fields.get("replaced_by"), "author": author_of(node), "text": fields["text"]}
    return {name: value for name, value in row.items() if value is not None}


def things_of(project, node):
    """The ticket first, then its comments and reviews by their numbers; one without words gives none."""
    name = "%s-%d" % (project.name, node["number"])
    title = cut(LINE_SIGNS.sub(" ", node["title"]), TITLE_MOST)
    yield thing(project, node, id=name, kind="ticket", title=title, state=node["state"].lower(),
                replaced_by=replacing(project, node), text=words_of(node))
    said = [(int(part["fullDatabaseId"]), "message", part) for part in node["comments"]["nodes"]]
    said += [(int(part["fullDatabaseId"]), "review", part) for part in node.get("reviews", {"nodes": []})["nodes"]]
    for number, kind, part in sorted(said, key=lambda row: row[:2]):
        if part["body"]:
            yield thing(project, part, id="%s-c%d" % (name, number), kind=kind, title=title, text=part["body"])


def line_of(row):
    """The line of a thing; None when it breaks the form."""
    try:
        sizes = [len(row[name].encode("utf-8")) for name in ("id", "link", "text")]
        whole = json.dumps(row, ensure_ascii=False, separators=(",", ":")).encode("utf-8")
    except UnicodeEncodeError:
        return None
    good = all(size <= most for size, most in zip(sizes, (ID_MOST, LINK_MOST, TEXT_MOST), strict=True))
    return whole + b"\n" if good else None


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


def put_json(path, value):
    put(path, json.dumps(value).encode() + b"\n")


def get_json(path):
    try:
        with open(path, "rb") as stream:
            return json.loads(stream.read())
    except (FileNotFoundError, ValueError):
        return None


class Folder:
    """The files of one project: 100 tickets each, a ticket with its comments and reviews."""

    def __init__(self, out, project):
        self.project = project
        self.path = os.path.join(out, project.name)
        os.makedirs(self.path, exist_ok=True)
        self.about, self.progress = self.inside("about.json"), self.inside("progress.json")
        self.written = 0

    def inside(self, name):
        return os.path.join(self.path, name)

    def file_of(self, number):
        return self.inside("%06d.things.jsonl" % ((number + FILE_TICKETS - 1) // FILE_TICKETS * FILE_TICKETS))

    def number_of(self, line):
        return int(json.loads(line)["id"][len(self.project.name) + 1:].split("-")[0])

    def tickets(self, path):
        """The lines of a file by the number of their ticket."""
        found = collections.defaultdict(list)
        with contextlib.suppress(FileNotFoundError):
            with open(path, "rb") as stream:
                for line in stream:
                    found[self.number_of(line)].append(line)
        return found

    def write(self, path, tickets):
        self.written += put(path, b"".join(line for number in sorted(tickets) for line in tickets[number]))

    def store(self, tickets):
        """Takes tickets, number to lines, in the place of what was there under the same numbers."""
        for path in sorted({self.file_of(number) for number in tickets}):
            fresh = {number: lines for number, lines in tickets.items() if self.file_of(number) == path}
            self.write(path, {**self.tickets(path), **fresh})

    def keep_only(self, seen):
        for name in sorted(os.listdir(self.path)):
            if name.endswith(".things.jsonl"):
                old = self.tickets(self.inside(name))
                self.write(self.inside(name), {number: lines for number, lines in old.items() if number in seen})


class Reading:
    """One run over one project. What stands in progress.json survives a stop, and the next run goes on from there."""

    def __init__(self, program, folder, everything):
        self.program, self.folder, self.refused = program, folder, 0
        about, old = get_json(folder.about), get_json(folder.progress)
        whole = everything or about is None
        fits = old is not None and old["repository"] == folder.project.repository and (old["whole"] or not whole)
        since = None if whole else about["read_ms"] - OVERLAP_MS
        self.state = old if fits else {"repository": folder.project.repository, "whole": whole, "since_ms": since,
                                       "start_ms": time.time_ns() // 1000000, "part": "issues", "after": None, "seen": []}

    def page(self):
        state, project = self.state, self.folder.project
        if state["part"] == "issues":
            since = None if state["whole"] else time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime(state["since_ms"] // 1000))
            return ask(self.program, project, ISSUES, after=state["after"], since=since)["page"]
        order = OLDEST_FIRST if state["whole"] else NEWEST_CHANGE_FIRST
        return ask(self.program, project, PULLS, after=state["after"], order=order)["page"]

    def is_old(self, node):
        """Only for pull requests: the ticket system itself leaves out old issues, by whole seconds and not by milliseconds."""
        state = self.state
        return state["part"] == "pulls" and not state["whole"] and time_ms(node["updatedAt"]) < state["since_ms"]

    def fill(self, node):
        """Reads the comments and reviews that did not fit into the page."""
        for name in ("comments", "reviews"):
            part = node.get(name)
            while part and part["pageInfo"]["hasNextPage"]:
                more = ask(self.program, self.folder.project, MORE % (WORDS, name, WORDS), after=part["pageInfo"]["endCursor"],
                           number=node["number"])["ticket"][name]
                part["nodes"] += more["nodes"]
                part["pageInfo"] = more["pageInfo"]

    def lines(self, node):
        lines = [line_of(row) for row in things_of(self.folder.project, node)]
        self.refused += lines.count(None)
        return [line for line in lines if line]

    def step(self):
        """Reads and stores one page; False when the last page of the last part is stored."""
        page, state = self.page(), self.state
        nodes = [node for node in page["nodes"] if not self.is_old(node)]
        for node in nodes:
            self.fill(node)
        self.folder.store({node["number"]: self.lines(node) for node in nodes})
        state["seen"] += [node["number"] for node in nodes] if state["whole"] else []
        state["after"] = page["pageInfo"]["endCursor"]
        if page["pageInfo"]["hasNextPage"] and len(nodes) == len(page["nodes"]):
            return True
        state["part"], state["after"], last = "pulls", None, state["part"] == "pulls"
        return not last

    def run(self):
        while self.step():
            put_json(self.folder.progress, self.state)
        if self.state["whole"]:
            self.folder.keep_only(set(self.state["seen"]))
        put_json(self.folder.about, {"source": "tickets-" + self.folder.project.name, "read_ms": self.state["start_ms"]})
        with contextlib.suppress(FileNotFoundError):
            os.unlink(self.folder.progress)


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


def read_project(words, project, everything):
    folder = Folder(words["out"], project)
    reading = Reading(words["gh"], folder, everything)
    try:
        reading.run()
    finally:
        print("%s: %d files written, %d refused" % (project.name, folder.written, reading.refused))


def run(path, everything):
    words, projects = read_config(path)
    code = DONE
    with open_folder(words["out"]):
        for project in projects:
            try:
                read_project(words, project, everything)
            except Stop as stop:
                if stop.code in (LIMIT, SIGN_IN):
                    raise
                say("%s: %s" % (project.name, stop))
                code = code or stop.code
    return code


def main(arguments):
    if len(arguments) not in (1, 2) or arguments[1:] not in ([], ["--all"]):
        say("ticketwords.py CONFIG [--all]")
        return USAGE
    try:
        return run(arguments[0], len(arguments) == 2)
    except Stop as stop:
        say(str(stop))
        return stop.code
    except OSError:
        say("the folder of the things cannot be used")
        return STATE


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
