"""An invented /proc and control group folder, and rows of invented commands."""

import hashlib
import json
import os
import pathlib
import re
import sys
import tempfile

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent.parent))

import processes

BOOT = 1700000000
MINUTE = 60000
NOW = BOOT * 1000 + 60 * MINUTE
TICKS = os.sysconf("SC_CLK_TCK")
HEADER = "  sl  local_address rem_address   st tx_queue rx_queue tr tm->when retrnsmt   uid  timeout inode\n"
SOCKET = "%4d: 0100007F:1F90 0100007F:A1B2 %s 00000000:00000000 00:00000000 00000000 1000 0 %d 1 0"


def opened(text, start=NOW - 30 * MINUTE, session="s"):
    letters = re.sub("[^A-Za-z0-9]", "", text).encode()
    return processes.Open(session, start, len(letters), hashlib.sha256(letters).hexdigest()[:16])


def line_of(kind, content, at, **members):
    return json.dumps({"type": kind, "message": {"content": content}, "timestamp": at, "sessionId": "s", **members}) + "\n"


def call(name, at, command="make", **more):
    return line_of("assistant", [{"type": "tool_use", "id": name, "name": "Bash", "input": {"command": command, **more}}], at)


def answer(name, at, text="done", failed=False):
    return line_of("user", [{"type": "tool_result", "tool_use_id": name, "content": text, "is_error": failed}], at)


class World:
    """Folders in the shape of the kernel's; the caller says when a process or group is there and what it used. `at` is the time in ms
    at which the processes are read, on a clock of its own."""

    def __init__(self, case):
        folder = tempfile.TemporaryDirectory()
        case.addCleanup(folder.cleanup)
        self.home = pathlib.Path(folder.name)
        self.proc, self.root = self.home / "proc", self.home / "groups"
        (self.proc / "net").mkdir(parents=True)
        (self.root / "agents").mkdir(parents=True)
        (self.proc / "stat").write_text("cpu 1 2\nbtime %d\n" % BOOT)
        self.sockets()
        self.locks("")
        self.process(1, ["/sbin/init"], group="/init", session=None)
        self.process(2, ["/bin/claude"], group="/session", session=None)
        self.source = processes.Processes(str(self.root / "agents"), str(self.proc), str(self.root))
        self.at = 0
        self.source.clock = lambda: self.at

    def sockets(self, *states):
        lines = [SOCKET % (number, state, 700 + number) for number, state in enumerate(states)]
        (self.proc / "net" / "tcp").write_text(HEADER + "".join(line + "\n" for line in lines))

    def locks(self, text):
        (self.proc / "locks").write_text(text)

    def group(self, name, used=0):
        (self.root / "agents" / name).mkdir(exist_ok=True)
        (self.root / "agents" / name / "cpu.stat").write_text("usage_usec %d\nuser_usec 0\n" % used)

    def drop_group(self, name):
        (self.root / "agents" / name / "cpu.stat").unlink()

    def process(self, pid, args, group="one", name=None, parent=2, start=NOW - 30 * MINUTE, session="s", state="S", files=()):
        """`group` lies in the folder of the commands, or anywhere when it begins with a slash."""
        folder = self.proc / str(pid)
        (folder / "fd").mkdir(parents=True, exist_ok=True)
        ticks = (start - BOOT * 1000) * TICKS // 1000
        name = os.path.basename(args[0]) if name is None else name
        (folder / "stat").write_text("%d (%s) %s %d %s %d 0\n" % (pid, name, state, parent, " ".join("0" * 17), ticks))
        (folder / "cgroup").write_text("0::%s\n" % (group if group.startswith("/") else "/agents/" + group))
        (folder / "cmdline").write_bytes(b"".join(arg.encode() + b"\0" for arg in args))
        (folder / "environ").write_text("OTHER=x\0" + ("CLAUDE_CODE_SESSION_ID=%s\0" % session if session else ""))
        for number, target in files:
            (folder / "fd" / str(number)).unlink(missing_ok=True)
            (folder / "fd" / str(number)).symlink_to(target)

    def shell(self, pid, text, **more):
        quoted = text.replace("'", "'\"'\"'")
        self.process(pid, ["/bin/bash", "-c", "source /x/snapshot.sh && eval '%s' && pwd" % quoted], **more)

    def end(self, pid):
        os.rename(self.proc / str(pid), self.home / ("ended-%d" % pid))
