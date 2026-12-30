"""collect.py RUNS WORKFLOW: the answers of a hosted merge queue, one line for each tree, out of a list of runs that was saved before.

RUNS is JSON as the hosting service gives it: a list of runs, an object with `workflow_runs`, or a list of such objects.
Opens no connection. Exit 0: written. Exit 1: usage. Exit 2: the list cannot be used; nothing is written.
"""

import datetime
import json
import re
import sys

ANSWERS = {"success": "green", "failure": "red", "timed_out": "red"}
CHECK_BYTES = 255


class Unusable(Exception):
    """The list is not what the program can read, or something in it is missing."""


def runs_of(saved):
    if isinstance(saved, dict):
        saved = [saved]
    if not isinstance(saved, list) or not all(isinstance(part, dict) for part in saved):
        raise Unusable("the file is no list of runs")
    runs = []
    for part in saved:
        runs += part["workflow_runs"] if "workflow_runs" in part else [part]
    return runs


def seconds_of(run):
    start, end = (datetime.datetime.strptime(run[name], "%Y-%m-%dT%H:%M:%SZ") for name in ("run_started_at", "updated_at"))
    seconds = int((end - start).total_seconds())
    if seconds < 0:
        raise Unusable("run %d ends before it starts" % run["id"])
    return seconds


def tree_of(run):
    tree = run["head_commit"]["tree_id"]
    if not re.fullmatch("[0-9a-f]{40}", tree):
        raise Unusable("run %d has no tree" % run["id"])
    return "git:" + tree


def first_red(run):
    """The failed job that ended first; without a list of jobs the name of the workflow."""
    failed = [job for job in run.get("jobs", []) if ANSWERS.get(job["conclusion"]) == "red"]
    name = min(failed, key=lambda job: job["completed_at"])["name"] if failed else run["name"]
    shown = " ".join(re.sub(r"[\x00-\x20\x7f]+", " ", name).split())
    return shown.encode()[:CHECK_BYTES].decode("utf-8", "ignore") or "without a name"


def check_attempts(runs):
    """A repeated run shows only its last attempt. Without the ones before it nobody knows the first answer."""
    seen = {(run["id"], run["run_attempt"]) for run in runs}
    for number, attempt in sorted(seen):
        if attempt > 1 and (number, attempt - 1) not in seen:
            raise Unusable("run %d was repeated, and its attempt %d is not in the list" % (number, attempt - 1))


def line_of(tree, run):
    answer = ANSWERS[run["conclusion"]]
    return "%s\t%s\t%d\t%s\n" % (tree, answer, seconds_of(run), first_red(run) if answer == "red" else "-")


def collect(saved, workflow):
    runs = [run for run in runs_of(saved) if run["event"] == "merge_group" and run["name"] == workflow]
    if not runs:
        raise Unusable("no run of the merge queue has the workflow %s" % workflow)
    check_attempts(runs)
    lines = {}
    for run in sorted(runs, key=lambda run: (run["run_started_at"], run["id"], run["run_attempt"])):
        tree = tree_of(run)
        if lines.get(tree) is None:
            lines[tree] = line_of(tree, run) if run["conclusion"] in ANSWERS else None
    return "".join(line or "%s\tnone\t0\t-\n" % tree for tree, line in lines.items())


def main(arguments):
    if len(arguments) != 2:
        sys.stderr.write("usage: collect.py RUNS WORKFLOW\n")
        return 1
    try:
        with open(arguments[0], encoding="utf-8") as file:
            text = collect(json.load(file), arguments[1])
    except (Unusable, OSError, ValueError) as error:
        sys.stderr.write("collect: %s\n" % error)
        return 2
    except (KeyError, TypeError, AttributeError) as error:
        sys.stderr.write("collect: a run lacks something or has another form: %s\n" % error)
        return 2
    sys.stdout.write(text)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
