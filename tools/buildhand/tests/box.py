#!/usr/bin/env python3
"""A pretended docker for the tests: a box is a file, and a program runs in the folder that is mounted first."""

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
if words[0] == "run":
    given = {word: words[place + 1] for place, word in reversed(list(enumerate(words[:-1])))}
    if (room / given["--name"]).exists():
        sys.exit(125)
    (room / given["--name"]).write_text(json.dumps([given["--label"].split("=")[1], given["-v"].split(":")[0], next(word for word in words if word.endswith(":/hand:ro")).split(":")[0]]), encoding="utf-8")
elif words[0] == "rm":
    if not (room / "stalls").exists():
        (room / words[-1]).unlink(missing_ok=True)
        shutil.rmtree(room / f"held-{words[-1]}", ignore_errors=True)
elif words[0] == "inspect":
    if (room / "away").exists() or not (room / words[-1]).exists():
        sys.exit("Cannot connect to the Docker daemon" if (room / "away").exists() else "Error: No such object")
    print("true", json.loads((room / words[-1]).read_text(encoding="utf-8"))[0])
elif words[0] == "exec":
    _, folder, hand = json.loads((room / words[1]).read_text(encoding="utf-8"))
    if (room / "no-checks").exists() and "/hand/check.py" in words:
        code, _, line = (room / "no-checks").read_text(encoding="utf-8").partition(" ")
        print(line)
        sys.exit(int(code))
    (room / f"held-{words[1]}").mkdir(exist_ok=True)
    os.environ["HELD"] = str(room / f"held-{words[1]}")  # what a box keeps from one program to the next
    code = subprocess.run([word.replace("/hand/", f"{hand}/", 1) if word.startswith("/hand/") else word for word in words[2:]], cwd=folder, check=False).returncode
    sys.exit(code if code >= 0 else 128 - code)
