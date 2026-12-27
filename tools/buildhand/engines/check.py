"""check.py FOLDER COMMAND... : runs one house rule. The last line is its exit code, or the reason why that code says nothing about the change."""

import collections
import subprocess
import sys

import hand

LAST = 5


def main():
    watch, last = hand.Watch(sys.argv[1], "/tmp"), collections.deque(maxlen=LAST)
    with subprocess.Popen(sys.argv[2:], stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors="replace") as ran:
        for line in ran.stdout:
            print(line.rstrip("\n"), flush=True)
            last.append(line)
    why = watch.short("".join(last)) if ran.returncode else ""
    if ran.returncode < 0:
        why = why or f"ended by signal {-ran.returncode}"
    hand.tell("fault", why) if why else hand.tell("exit", ran.returncode)


if __name__ == "__main__":
    main()
