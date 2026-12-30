"""What every engine says to buildhand: lines with tabs, `hand` first. All other lines only go into the log."""

import os
import re
import threading
import time

LEAST_ROOM = 200_000_000
MACHINE = re.compile(r"(unable to execute command: Killed|\bKilled\b|terminated by signal 9|signal 9 \[|Cannot allocate memory|No space left on device|"
                     r"[Bb]uck daemon event bus|h2 protocol error|[Bb]roken pipe|[Cc]ould not resolve|[Tt]emporary failure in name|[Nn]etwork is unreachable|[Ff]ailed to connect|[Cc]onnection refused|error sending request|dns error|No certs or cert errors)")
SOURCE = re.compile(r"^(\[[^]]*\])? *\d* *\|.*$", re.MULTILINE)
CGROUP = "/sys/fs/cgroup"


def tell(word, *values):
    print("\t".join(["hand", word, *(" ".join(str(value).split()) for value in values)]), flush=True)


def number(name, word=""):
    """A figure of this box; 0 when it cannot be read."""
    try:
        with open(f"{CGROUP}/{name}", encoding="ascii") as file:
            return int(next(line for line in file if line.startswith(word)).split()[-1])
    except (OSError, StopIteration, ValueError):
        return 0


class Watch:
    """Follows the memory of the box, and knows at the end whether memory or disk ran out."""

    def __init__(self, *out):
        self.out, self.peak, self.killed = out, 0, number("memory.events", "oom_kill ")
        threading.Thread(target=self.follow, daemon=True).start()

    def follow(self):
        while True:
            self.peak = max(self.peak, number("memory.current"))
            time.sleep(0.5)

    def short(self, said):
        """What the machine lacked while something failed, or nothing. Lines of source beside a compile error are no words of the machine."""
        found = MACHINE.search(SOURCE.sub("", said))
        if number("memory.events", "oom_kill ") > self.killed:
            return "the memory of the box ran out"
        if any(room.f_bavail * room.f_frsize < LEAST_ROOM for room in map(os.statvfs, self.out)):
            return "the disk of the box ran out"
        return f"the machine failed: {found.group(0)}" if found else ""

    def end(self, right, said="", unknown=""):
        """`right`: nothing failed. When something did, a machine that ran out of something is the reason and not the change; so is what has no known reason."""
        tell("peak", max(self.peak, number("memory.current")))
        room = os.statvfs(self.out[0])
        tell("held", (room.f_blocks - room.f_bfree) * room.f_frsize)
        short = "" if right else self.short(said)
        if short or unknown:
            tell("fault", short or unknown)
        else:
            tell("end")
