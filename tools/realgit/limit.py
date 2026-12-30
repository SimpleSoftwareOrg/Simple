"""limit.py SECONDS COMMAND...: runs the command and then ends everything that it started, also what has a session of its own.

Exit code: that of the command; 128 and the number of the signal that ended it; 124 when the time was over; 125 when a program is left.
"""

import contextlib
import ctypes
import os
import resource
import signal
import subprocess
import sys
import time

BECOME_SUBREAPER = 36
FILE_MOST = 256 << 20


def descendants():
    """All programs below this one. What loses its parent moves up to this one, because it is a subreaper."""
    above = {}
    for name in filter(str.isdigit, os.listdir("/proc")):
        with contextlib.suppress(OSError):
            with open("/proc/%s/stat" % name, "rb") as stream:
                above[int(name)] = int(stream.read().rsplit(b")", 1)[1].split()[1])
    found, newest = set(), {os.getpid()}
    while newest:
        newest = {number for number, parent in above.items() if parent in newest}
        found |= newest
    return found


def collect():
    with contextlib.suppress(ChildProcessError):
        while os.waitpid(-1, os.WNOHANG)[0]:
            pass


def end_all():
    for _ in range(500):
        left = descendants()
        if not left:
            return True
        for number in left:
            with contextlib.suppress(OSError):
                os.kill(number, signal.SIGKILL)
        time.sleep(0.01)
        collect()
    return False


def small_files():
    resource.setrlimit(resource.RLIMIT_FSIZE, (FILE_MOST, FILE_MOST))


def main(words):
    if ctypes.CDLL(None).prctl(BECOME_SUBREAPER, 1, 0, 0, 0) != 0:
        print("limit: this system has no subreaper", file=sys.stderr)
        return 125
    program = subprocess.Popen(words[1:], preexec_fn=small_files)
    try:
        code = program.wait(int(words[0]))
    except subprocess.TimeoutExpired:
        code = 124
    if not end_all():
        print("limit: a program did not end", file=sys.stderr)
        return 125
    return code if code >= 0 else 128 - code


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
