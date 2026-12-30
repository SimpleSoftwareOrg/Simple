#!/usr/bin/env python3
"""A pretended docker for the tests: a box is a file, and a program runs in the folder that is mounted first. Each box has a place HELD of its own."""

import contextlib
import fcntl
import json
import os
import pathlib
import shutil
import subprocess
import sys

room = pathlib.Path(os.environ["BOX_ROOM"])
words = sys.argv[1:]
with open(room / "calls", "a", encoding="utf-8") as calls:
    calls.write(json.dumps(words) + "\n")


def of(name):
    return json.loads((room / name).read_text(encoding="utf-8"))


def inside(name, command):
    """Runs a command with the paths that the mounts of this box give it."""
    mounts = of(name)["mounts"]
    for word in ("check", "program"):
        if (room / f"no-{word}s").exists() and f"/hand/{word}.py" in command:
            code, _, line = (room / f"no-{word}s").read_text(encoding="utf-8").partition(" ")
            print(line)
            return int(code)
    held = room / f"held-{name}"
    held.mkdir(exist_ok=True)
    for place, word in enumerate(command):
        for at in ("/hand", "/judge"):
            if word.startswith(f"{at}/"):
                command[place] = mounts[at] + word.removeprefix(at)
    code = subprocess.run(command, cwd=next(iter(mounts.values())), env={**os.environ, "HELD": str(held), "TMPDIR": str(held)}, check=False).returncode
    return code if code >= 0 else 128 - code


def gone(name):
    if not (room / "stalls").exists():
        (room / name).unlink(missing_ok=True)
        shutil.rmtree(room / f"held-{name}", ignore_errors=True)


def short():
    """A box without the memory that it needs. The file holds that, and before it a word of the boxes that it is about, if not of all programs."""
    if not (room / "needs").exists():
        return False
    *about, needs = (room / "needs").read_text(encoding="utf-8").split(" ")
    if (about or ["/hand/program.py"])[0] not in words or any(word.startswith(needs) if needs.endswith("=") else word == needs for word in words):
        return False
    print("hand\tpeak\t1\nhand\tfault\tthe memory of the box ran out")
    return True


if words[0] == "volume":
    path = room / f"volume-{words[-1]}"
    if words[1] == "create":
        path.touch()
    elif words[1] == "rm" and not (room / "stalls").exists() and not (room / "full").exists():
        path.unlink(missing_ok=True)
    elif words[1] == "inspect" and ((room / "away").exists() or not path.exists()):
        sys.exit("Cannot connect to the Docker daemon" if (room / "away").exists() else "Error: No such volume")
elif words[0] == "run":
    given = {word: words[place + 1] for place, word in reversed(list(enumerate(words[:-1])))}
    if (room / given["--name"]).exists():
        sys.exit(125)
    mounts = dict(reversed(words[place + 1].split(":")[:2]) for place, word in enumerate(words) if word == "-v")
    labels = dict(words[place + 1].split("=", 1) for place, word in enumerate(words) if word == "--label")
    limit = next((word for word in words if word.startswith("--memory=")), "--memory=0").partition("=")[2]
    beside = room / f".{given['--name']}.new"
    beside.write_text(json.dumps({"labels": labels, "mounts": mounts, "limit": limit}), encoding="utf-8")
    beside.replace(room / given["--name"])
    if words[1] == "-d" and "held" not in labels.values():
        with open(room / "door", "a", encoding="ascii") as door:
            with contextlib.suppress(BlockingIOError):
                fcntl.flock(door, fcntl.LOCK_EX | fcntl.LOCK_NB)
                (room / "door-was-open").touch()
    if words[1] != "-d":
        code = 0 if short() else inside(given["--name"], words[words.index("timeout"):])
        gone(given["--name"])
        sys.exit(code)
elif words[0] == "ps":
    if (room / "no-list").exists():
        sys.exit("Cannot connect to the Docker daemon")
    label, _, value = words[-1].removeprefix("label=").partition("=")
    print("\n".join(path.name for path in room.glob("buildhand-*") if label in of(path.name)["labels"] and value in ("", of(path.name)["labels"][label])))
elif words[0] == "rm":
    for name in words[2:]:
        gone(name)
elif words[0] == "inspect":
    if (room / "away").exists():
        sys.exit("Cannot connect to the Docker daemon")
    names = words[words.index("-f") + 2:] if "-f" in words else words[-1:]
    here = [name for name in names if (room / name).exists() and not (room / f"gone-{name}").exists()]
    for name in here:
        box = of(name)
        print(f"{box['limit']} {box['labels'].get('buildhand-memory', '')} /{name}" if "Memory" in words[words.index("-f") + 1] else f"true {box['labels'].get('buildhand')}") if "-f" in words else None
    if here != names:
        sys.exit("\n".join(f"Error: No such object: {name}" for name in names if name not in here))
elif words[0] == "exec":
    sys.exit(inside(words[1], words[2:]))
