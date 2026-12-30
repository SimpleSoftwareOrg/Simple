"""scripts.py MODE [--not-here FILE] [--first PREFIX] -- NAME... : names the Python tests tests/test_*.py of folders. It runs none of them."""

import argparse
import glob
import os

import hand


def main():
    parser = argparse.ArgumentParser(prog="scripts")
    parser.add_argument("mode")
    parser.add_argument("--not-here", default="")
    parser.add_argument("--first", default="script:")
    parser.add_argument("--warm", action="store_true")
    parser.add_argument("names", nargs="+")
    given = parser.parse_args()
    missing, watch, right = {}, hand.Watch("/tmp"), True
    if os.path.isfile(given.not_here):
        with open(given.not_here, encoding="utf-8") as file:
            missing = dict(line.split(maxsplit=1) for line in file if line.strip() and not line.startswith("#"))
    for name in given.names:
        files = sorted(glob.glob(f"{name.removeprefix(given.first)}/tests/test_*.py"))
        if not files:
            right = False
            hand.tell("red", name, "it has no such test")
            continue
        if given.mode != "release":
            files = []
        for file in files:
            if file in missing:
                hand.tell("gap", f"{file} cannot run here: {missing[file].strip()}")
            else:
                hand.tell("test", name, file, "", "file", file)
        if not (files and all(file in missing for file in files)):
            hand.tell("ran", name)
    watch.end(right)


if __name__ == "__main__":
    main()
