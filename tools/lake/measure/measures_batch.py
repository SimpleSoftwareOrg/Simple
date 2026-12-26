"""A change of the lake that is done as a whole or not at all: write aside, sync, rename.

LAKE/measure/batch/out holds the new files under their later names. `ready` is written last: with it a batch is finished by whoever comes
next, without it the batch is thrown away.
"""

import contextlib
import json
import os

import lake_files

BATCH = "measure/batch"


def write_text(path, text):
    with open(path, "w", encoding="utf-8", newline="\n") as stream:
        stream.write(text)


def clear(place):
    for folder, _, names in os.walk(place, topdown=False):
        for name in names:
            os.unlink(os.path.join(folder, name))
        os.rmdir(folder)


def remove(lake, names):
    folders = sorted({os.path.dirname(os.path.join(lake, name)) for name in names})
    for name in names:
        with contextlib.suppress(FileNotFoundError):
            os.unlink(os.path.join(lake, name))
    for folder in folders:
        if os.path.isdir(folder):
            lake_files.sync(folder)


def apply(lake):
    """Old files go first: between the two a reader may miss rows, but never sees one twice. The new files are safe in the batch."""
    place = os.path.join(lake, BATCH)
    with open(os.path.join(place, "ready"), encoding="utf-8") as stream:
        plan = json.load(stream)
    remove(lake, plan["gone"])
    for name in plan["new"]:
        fresh = os.path.join(place, "out", name)
        if os.path.exists(fresh):
            lake_files.put(fresh, os.path.join(lake, name))
    os.unlink(os.path.join(place, "ready"))
    lake_files.sync(place)
    clear(place)


def recover(lake):
    place = os.path.join(lake, BATCH)
    if os.path.exists(os.path.join(place, "ready")):
        apply(lake)
    elif os.path.isdir(place):
        clear(place)


class Batch:
    def __init__(self, lake):
        self.lake, self.place = lake, os.path.join(lake, BATCH)
        self.made, self.gone = [], []
        os.makedirs(self.place)
        lake_files.sync(os.path.dirname(self.place))
        lake_files.sync(lake)

    def work(self, name):
        return os.path.join(self.place, name)

    def new(self, name):
        path = os.path.join(self.place, "out", name)
        os.makedirs(os.path.dirname(path), exist_ok=True)
        self.made.append(name)
        return path

    def drop(self):
        clear(self.place)

    def finish(self):
        for name in self.made:
            lake_files.sync(os.path.join(self.place, "out", name))
        for folder, _, _ in os.walk(self.place):
            lake_files.sync(folder)
        gone = [name for name in self.gone if name not in self.made]
        write_text(self.work("plan"), json.dumps({"gone": gone, "new": self.made}))
        lake_files.sync(self.work("plan"))
        os.replace(self.work("plan"), self.work("ready"))
        lake_files.sync(self.place)
        apply(self.lake)
