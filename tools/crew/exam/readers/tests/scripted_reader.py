"""scripted_reader.py MODE BRIEF FOLDER USE FINDINGS [EXTRA]: stands for a reader agent in tests of readers.py."""

import json
import os
import pathlib
import re
import sys


def record_saw(folder, brief, extra):
    files = sorted(path.relative_to(folder).as_posix() for path in folder.rglob("*") if path.is_file())
    entry = {"files": files, "brief": brief}
    with open(extra, "a", encoding="utf-8") as stream:
        stream.write(json.dumps(entry) + "\n")


def load_answer(folder, brief, extra):
    table = json.loads(pathlib.Path(extra).read_text(encoding="utf-8"))
    for key, value in table.items():
        if key in brief:
            return value
    return {"lines": ["none"], "tokens": "100", "price": "500"}


def write_use(use, tokens="100", price="500"):
    pathlib.Path(use).write_text("tokens=%s price=%s\n" % (tokens, price), encoding="utf-8")


def main(mode, brief_path, folder_path, use, findings, extra=""):
    brief = pathlib.Path(brief_path).read_text(encoding="utf-8")
    folder = pathlib.Path(folder_path)
    out = pathlib.Path(findings)
    if mode == "limit":
        return 75
    if mode == "saw":
        record_saw(folder, brief, extra)
        out.write_text("none\n", encoding="utf-8")
        write_use(use)
        return 0
    if mode == "from_brief":
        named = re.search(r"into the file `([^`]+)`", brief)
        pathlib.Path(named.group(1)).write_text("finding changes/a.py 900 told by the brief\n", encoding="utf-8")
        write_use(use)
        return 0
    if mode == "none":
        out.write_text("none\n", encoding="utf-8")
        write_use(use)
        return 0
    if mode == "crash_after_none":
        out.write_text("none\n", encoding="utf-8")
        write_use(use)
        return 1
    if mode == "bad_missing":
        write_use(use)
        return 0
    if mode == "bad_empty":
        out.write_text("", encoding="utf-8")
        write_use(use)
        return 0
    if mode == "bad_garbage":
        out.write_text("looks broken somewhere\n", encoding="utf-8")
        write_use(use)
        return 0
    if mode == "bad_symlink":
        target = folder / "target.txt"
        target.write_text("none\n", encoding="utf-8")
        out.symlink_to(target)
        write_use(use)
        return 0
    if mode == "bad_over_limit":
        lines = ["finding changes/a.py 1 extra-%d" % index for index in range(201)]
        out.write_text("\n".join(lines) + "\n", encoding="utf-8")
        write_use(use)
        return 0
    if mode == "map":
        spec = load_answer(folder, brief, extra)
        out.write_text("\n".join(spec["lines"]) + "\n", encoding="utf-8")
        write_use(use, spec.get("tokens", "100"), spec.get("price", "500"))
        return 0
    raise SystemExit("unknown mode: %s" % mode)


if __name__ == "__main__":
    sys.exit(main(*sys.argv[1:]))
