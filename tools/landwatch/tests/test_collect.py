"""Tests of tools/landwatch/collect.py on invented runs: the first real answer of each tree counts."""

import contextlib
import importlib.util
import io
import json
import pathlib
import tempfile
import unittest

HERE = pathlib.Path(__file__).resolve()
SPEC = importlib.util.spec_from_file_location("collect", HERE.parents[1] / "collect.py")
collect = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(collect)

DAY = "2026-01-05T"


def tree(letter):
    return letter * 40


def run(number, letter, conclusion, start="08:00:00", end="08:10:00", **other):
    made = {"id": number, "run_attempt": 1, "name": "CI", "event": "merge_group", "conclusion": conclusion}
    made |= {"run_started_at": DAY + start + "Z", "updated_at": DAY + end + "Z", "head_commit": {"tree_id": tree(letter)}}
    return made | other


def job(name, conclusion, end):
    return {"name": name, "conclusion": conclusion, "completed_at": DAY + end + "Z"}


def lines(*wanted):
    return "".join("git:%s\t%s\t%d\t%s\n" % (tree(letter), *rest) for letter, *rest in wanted)


def answer(saved, workflow="CI"):
    out, err = io.StringIO(), io.StringIO()
    with tempfile.TemporaryDirectory() as folder:
        path = pathlib.Path(folder) / "runs.json"
        path.write_text(saved if isinstance(saved, str) else json.dumps(saved), encoding="utf-8")
        with contextlib.redirect_stdout(out), contextlib.redirect_stderr(err):
            code = collect.main([str(path), workflow])
    return code, out.getvalue(), err.getvalue()


class CollectTest(unittest.TestCase):
    def written(self, saved, *wanted):
        self.assertEqual(answer(saved), (0, lines(*wanted), ""))

    def refused(self, saved, reason, workflow="CI"):
        self.assertEqual(answer(saved, workflow), (2, "", "collect: " + reason + "\n"))

    def test_the_first_real_answer_counts(self):
        stopped = run(1, "a", "cancelled", "08:00:00", "08:01:00")
        red = run(2, "a", "failure", "08:02:00", "08:12:30")
        green = run(3, "a", "success", "09:00:00", "09:20:00")
        other = run(4, "b", "success", "08:30:00", "08:45:00")
        self.written([green, other, red, stopped], ("a", "red", 630, "CI"), ("b", "green", 900, "-"))

    def test_a_repeated_run_needs_all_its_attempts(self):
        second = run(7, "a", "success", "09:00:00", "09:10:00", run_attempt=2)
        self.refused([second], "run 7 was repeated, and its attempt 1 is not in the list")
        self.written([second, run(7, "a", "failure")], ("a", "red", 600, "CI"))

    def test_a_repeat_counts_by_its_own_start(self):
        stopped = run(7, "a", "cancelled", "08:00:00", "08:01:00")
        between = run(8, "a", "success", "09:00:00", "09:10:00")
        repeat = run(7, "a", "failure", "10:00:00", "10:10:00", run_attempt=2)
        self.written([repeat, between, stopped], ("a", "green", 600, "-"))

    def test_a_tree_without_a_real_answer_is_none(self):
        words = ("cancelled", "skipped", "neutral", "stale", "startup_failure", "action_required", None)
        self.written([run(number, "c", word) for number, word in enumerate(words, 1)], ("c", "none", 0, "-"))

    def test_the_first_red_check_is_the_job_that_ended_first(self):
        jobs = [job("all", "failure", "08:09:00"), job("fast", "success", "08:01:00"), job("unit\ttests  one", "timed_out", "08:04:00")]
        self.written([run(1, "a", "failure", jobs=jobs)], ("a", "red", 600, "unit tests one"))
        self.written([run(1, "a", "timed_out", jobs=[])], ("a", "red", 600, "CI"))
        self.written([run(1, "a", "failure", jobs=[job("\u00e4" * 200, "failure", "08:09:00")])], ("a", "red", 600, "\u00e4" * 127))

    def test_only_the_queue_and_the_workflow_count(self):
        runs = [run(1, "a", "failure", event="pull_request"), run(2, "a", "failure", name="Docs"), run(3, "a", "success")]
        self.written(runs, ("a", "green", 600, "-"))
        self.refused(runs, "no run of the merge queue has the workflow Other", "Other")

    def test_all_three_forms_of_the_list(self):
        one, two = run(1, "a", "success"), run(2, "b", "success", "08:01:00")
        for saved in ([one, two], {"workflow_runs": [one, two]}, [{"workflow_runs": [one]}, {"workflow_runs": [two]}]):
            self.written(saved, ("a", "green", 600, "-"), ("b", "green", 540, "-"))

    def test_a_list_that_cannot_be_used_writes_nothing(self):
        good = run(1, "a", "success")
        self.refused("3", "the file is no list of runs")
        self.refused([run(2, "b", "success", "08:11:00")], "run 2 ends before it starts")
        self.refused([good, run(2, "b", "success", head_commit={"tree_id": "ABC"})], "run 2 has no tree")
        self.refused([good, run(2, "b", "success", head_commit=None)], "a run lacks something or has another form: 'NoneType' object is not subscriptable")
        self.assertEqual(answer("[")[:2], (2, ""))
        with contextlib.redirect_stderr(io.StringIO()):
            self.assertEqual(collect.main([]), 1)


if __name__ == "__main__":
    unittest.main()
