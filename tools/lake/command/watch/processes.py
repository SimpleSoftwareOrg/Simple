"""Finds the processes of open shell commands and what these use. It only looks; no text of a process leaves this file."""

import collections
import functools
import hashlib
import os
import stat
import time

SESSION = b"CLAUDE_CODE_SESSION_ID="
SHELLS = frozenset(("bash", "dash", "sh", "zsh"))
INTERPRETERS = frozenset(("bash", "bun", "node", "python3", "sh"))
ELSEWHERE = frozenset(("adb", "agy", "buck2", "claude", "codex", "curl", "docker", "gh", "git-remote-http", "git-remote-https", "opencode",
                       "podman", "psql", "rsync", "scp", "sftp", "ssh", "wget"))
REAPERS = frozenset(("init", "systemd"))
ESTABLISHED = "01"
OUTPUTS = ("1", "2")
NEARER = 60000
OTHER_BYTES = bytes(byte for byte in range(256) if not (byte < 128 and chr(byte).isalnum()))

Open = collections.namedtuple("Open", "session start size digest")
Process = collections.namedtuple("Process", "pid name parent state group began")
Shell = collections.namedtuple("Shell", "pid session text group began")
Sight = collections.namedtuple("Sight", "found younger trouble usage files runs lock disk sleep elsewhere at",
                               defaults=(True, False, "", {}, {}, False, False, False, False, False, 0))
UNREADABLE = Sight(trouble="processes cannot be read")


def monotonic():
    """The time in ms on a clock that nobody sets and that stands still while the machine sleeps, as the processes do."""
    return time.monotonic_ns() // 1000000


class Processes:
    """`groups` is the folder with one control group per command; `proc` and `root` are where the kernel shows processes and groups.

    `clock` gives the time `at` of what is seen: that of the look at the processes, not of the reading of transcripts before it.
    """

    def __init__(self, groups, proc="/proc", root="/sys/fs/cgroup"):
        self.proc, self.root = proc, root
        self.folder = "/" + os.path.relpath(groups, root) + "/" if groups else None
        self.ticks = os.sysconf("SC_CLK_TCK")
        self.clock = monotonic

    def look(self, commands, late):
        """What is seen of each command of `late`, and whether shells of agents run but none of them fits a command."""
        at = self.clock()
        try:
            table = self.processes() if self.folder else {}
        except (OSError, ValueError):
            table = {}
        if not table:
            return dict.fromkeys(late, UNREADABLE), False
        shells, began = self.shells(table)
        fits = fitting(commands, shells)
        if shells and commands and not fits:
            return dict.fromkeys(late, Sight(trouble="processes not recognised")), True
        owners = owners_of(commands, fits, began)
        strangers = held_by_agents(table, shells)
        kernel = Kernel(self, table, at)
        return {name: self.sight(name, commands[name], owners, strangers, began, kernel) for name in late}, False

    def sight(self, name, command, owners, strangers, began, kernel):
        own = [group for group, names in owners.items() if name in names]
        if not command.size:
            return Sight(trouble="its text is not known")
        if not own:
            younger = any(shell.session in (command.session, None) and began[shell.group] > command.start for shell in strangers)
            return Sight(found=False, younger=younger, at=kernel.at)
        nearest = nearer({group: abs(began[group] - command.start) for group in own})
        if len(nearest) > 1:
            return Sight(trouble="two processes fit")
        if len(owners[nearest[0]]) > 1:
            return Sight(trouble="two commands fit")
        if not self.is_own(nearest[0]):
            return Sight(trouble="it has no control group of its own")
        return kernel.sight(nearest[0])

    def is_own(self, group):
        return group.startswith(self.folder)

    def group_of(self, path):
        """The control group of a command also when the process lies in a folder below it."""
        return self.folder + path[len(self.folder):].split("/")[0] if self.is_own(path) else path

    def processes(self):
        boot = next(int(line.split()[1]) for line in self.lines("stat") if line.startswith("btime ")) * 1000
        table = {}
        for pid in filter(str.isdigit, os.listdir(self.proc)):
            try:
                process = self.process(pid, boot)
            except (OSError, StopIteration, IndexError, ValueError):
                continue
            if process.state not in "ZX":
                table[pid] = process
        return table

    def process(self, pid, boot):
        """The name stands in the file as it is, with any brackets and line ends, so only the last bracket ends it."""
        head, _, tail = self.text(pid, "stat").rpartition(")")
        fields = tail.split()
        path = next(line[3:] for line in self.lines(pid, "cgroup") if line.startswith("0::"))
        return Process(pid, head.partition("(")[2], fields[1], fields[0], self.group_of(path),
                       boot + int(fields[19]) * 1000 // self.ticks)

    def shells(self, table):
        """Processes that carry a session, with the letters of their arguments, and the first start in each of their groups."""
        found, began = [], {}
        for process in table.values():
            if not (self.is_own(process.group) or process.name in SHELLS):
                continue
            try:
                names = self.bytes(process.pid, "environ").split(b"\0")
                text = self.bytes(process.pid, "cmdline").translate(None, OTHER_BYTES) if process.name in SHELLS else b""
                session = next((name[len(SESSION):].decode("ascii", "replace") for name in names if name.startswith(SESSION)), "")
            except OSError:
                session, text = None, b""
            if session or (session is None and self.is_own(process.group)):
                found.append(Shell(process.pid, session, text, process.group, process.began))
                began[process.group] = min(process.began, began.get(process.group, process.began))
        return found, began

    def bytes(self, *names):
        with open(os.path.join(self.proc, *names), "rb") as stream:
            return stream.read()

    def text(self, *names):
        return self.bytes(*names).decode("utf-8", "replace")

    def lines(self, *names):
        return self.text(*names).removesuffix("\n").split("\n")


class Kernel:
    """What one look needs once for all commands: who is whose child, who is blocked by a lock, which sockets are connected."""

    def __init__(self, source, table, at):
        self.source, self.table, self.at = source, table, at
        self.children, self.members = {}, {}
        for process in table.values():
            self.children.setdefault(process.parent, []).append(process)
            self.members.setdefault(process.group, []).append(process)
        self.blocked = {words[words.index("->") + 4] for words in self.words("locks") if "->" in words}
        self.connected = {"socket:[%s]" % words[9] for table in ("tcp", "tcp6") for words in self.words("net", table)
                          if words[3] == ESTABLISHED}

    def words(self, *names):
        try:
            return [line.split() for line in self.source.lines(*names) if line]
        except OSError:
            return []

    def family(self, group):
        """The processes of the group and all their descendants, wherever these lie."""
        family, new = {}, list(self.members[group])
        while new:
            process = new.pop()
            if process.pid not in family:
                family[process.pid] = process
                new.extend(self.children.get(process.pid, ()))
        return family.values()

    def sight(self, group):
        family, at = self.family(group), self.source.clock()
        try:
            usage = {name: self.usage(name) for name in {process.group for process in family}}
        except (OSError, StopIteration):
            return Sight(trouble="a control group vanished")
        files, connected = {}, False
        for process in family:
            connected = self.look_at_files(process.pid, files) or connected
        states = {process.state for process in family}
        return Sight(usage=usage, files=files, runs="R" in states, lock=any(process.pid in self.blocked for process in family),
                     disk="D" in states, sleep=any(process.name == "sleep" for process in family),
                     elsewhere=connected or any(self.is_elsewhere(process) for process in family), at=at)

    def usage(self, group):
        with open(self.source.root + group + "/cpu.stat", encoding="ascii") as stream:
            return next(int(line.split()[1]) for line in stream if line.startswith("usage_usec "))

    def look_at_files(self, pid, files):
        """Notes the size of each file the process writes its output to. True when it holds a connected socket."""
        folder, connected = os.path.join(self.source.proc, pid, "fd"), False
        try:
            names = os.listdir(folder)
        except OSError:
            names = []
        for name in names:
            path = os.path.join(folder, name)
            try:
                connected = connected or os.readlink(path) in self.connected
                state = os.stat(path) if name in OUTPUTS else None
            except OSError:
                continue
            if state is not None and stat.S_ISREG(state.st_mode):
                files[state.st_dev, state.st_ino] = state.st_size
        return connected

    def is_elsewhere(self, process):
        try:
            words = self.source.bytes(process.pid, "cmdline").decode("utf-8", "replace").split("\0")
        except OSError:
            words = [""]
        names = [os.path.basename(word) for word in words[:2]]
        return not ELSEWHERE.isdisjoint([process.name] + names[:2 if names[0] in INTERPRETERS else 1])


def held_by_agents(table, shells):
    """The shells in groups that an agent began with a program whose text cannot be compared. What a finished command left behind was
    taken over by the system, and a group that a command of the same session began belongs to that command."""
    known = {(shell.group, shell.session) for shell in shells}
    compared = {shell.pid for shell in shells if shell.text}
    holders = {}
    for process in table.values():
        parent = table.get(process.parent)
        if parent is not None and parent.group != process.group and parent.name not in REAPERS and process.pid not in compared:
            holders.setdefault(process.group, set()).add(parent.group)
    return [shell for shell in shells if any((holder, shell.session) not in known for holder in holders.get(shell.group, ()))]


def fitting(commands, shells):
    """The open commands whose letters and digits stand in the arguments of a shell of their session, for each group."""
    fits = {}
    for shell in shells:
        for name, command in commands.items():
            if command.session == shell.session and command.size and holds(shell.text, command.size, command.digest):
                fits.setdefault(shell.group, set()).add(name)
    return fits


@functools.lru_cache(maxsize=4096)
def holds(text, size, digest):
    return any(hashlib.sha256(text[at:at + size]).hexdigest()[:len(digest)] == digest for at in range(len(text) - size + 1))


def owners_of(commands, fits, began):
    """The commands of each group. Of two that fit only the one that began much nearer counts."""
    return {group: set(nearer({name: abs(began[group] - commands[name].start) for name in names})) for group, names in fits.items()}


def nearer(distances):
    ranked = sorted(distances, key=distances.get)
    if len(ranked) > 1 and distances[ranked[1]] - distances[ranked[0]] <= NEARER:
        return ranked
    return ranked[:1]
