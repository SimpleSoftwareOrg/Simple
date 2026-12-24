import os
import sys
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import world  # finds the scripts

from command_answer import Answers, Facts, answer_of
from processes import Sight

IDLE = dict(share=0.0)
ROWS = (
    (dict(missed=2), "gone"),
    (dict(missed=1), "cannot tell: not seen at this look"),
    (dict(missed=2, younger=True), "cannot tell: no process found"),
    (dict(trouble="two commands fit"), "cannot tell: two commands fit"),
    (dict(), "cannot tell: watched for less than a minute"),
    (dict(share=0.1), "working slowly"),
    (dict(IDLE, lock=True), "waiting: lock"),
    (dict(IDLE, disk=True), "waiting: disk"),
    (dict(IDLE, sleep=True), "waiting: sleep"),
    (dict(IDLE, elsewhere=True), "cannot tell: elsewhere"),
    (dict(share=0.0199), "stuck"),
    (dict(share=0.02), "cannot tell: little work"),
    (dict(IDLE, runs=True), "cannot tell: little work"),
)
BOTH = (
    (dict(missed=2, trouble="x"), "gone"),
    (dict(missed=1, trouble="x"), "cannot tell: not seen at this look"),
    (dict(missed=2, younger=True, trouble="x"), "cannot tell: no process found"),
    (dict(trouble="x", share=None), "cannot tell: x"),
    (dict(trouble="x", share=1.0), "cannot tell: x"),
    (dict(share=None, grew=True), "cannot tell: watched for less than a minute"),
    (dict(share=0.1, lock=True), "working slowly"),
    (dict(IDLE, lock=True, disk=True), "waiting: lock"),
    (dict(IDLE, disk=True, sleep=True), "waiting: disk"),
    (dict(IDLE, sleep=True, elsewhere=True), "waiting: sleep"),
    (dict(IDLE, elsewhere=True), "cannot tell: elsewhere"),
    (dict(share=0.0), "stuck"),
)


class Table(unittest.TestCase):
    def test_each_row(self):
        for facts, answer in ROWS:
            with self.subTest(answer=answer):
                self.assertEqual(answer_of(Facts(**facts)), answer)
        self.assertEqual(answer_of(Facts(share=0.0, grew=True)), "working slowly")
        self.assertEqual(answer_of(Facts(share=0.0999)), "cannot tell: little work")

    def test_of_two_rows_that_match_the_first_wins(self):
        for facts, answer in BOTH:
            with self.subTest(answer=answer):
                self.assertEqual(answer_of(Facts(**facts)), answer)


class Looks(unittest.TestCase):
    """What `Answers` keeps from look to look."""

    def setUp(self):
        self.answers = Answers()

    def look(self, second, **sight):
        return self.answers.look({"c": Sight(at=second * 1000, **sight)})["c"]

    def test_sixty_seconds_are_needed(self):
        self.assertEqual(self.look(0, usage={"g": 5}), "cannot tell: watched for less than a minute")
        self.assertEqual(self.look(59.999, usage={"g": 5}), "cannot tell: watched for less than a minute")
        self.assertEqual(self.look(60, usage={"g": 5}), "stuck")

    def test_the_last_minute_counts_and_not_the_time_before(self):
        for second in range(0, 300, 30):
            self.look(second, usage={"g": min(second, 120) * 1000000})
        self.assertEqual(self.look(300, usage={"g": 120 * 1000000}), "stuck")
        self.assertEqual(self.look(330, usage={"g": 126 * 1000000}), "working slowly")

    def test_a_group_that_shrinks_or_vanishes_is_no_time(self):
        for later in ({}, {"g": 4}, {"h": 90000000}):
            self.answers = Answers()
            self.look(0, usage={"g": 5})
            self.assertEqual(self.look(60, usage=later), "cannot tell: a control group vanished")

    def test_a_group_seen_only_in_between_counts_as_vanished(self):
        self.look(0, usage={"g": 5})
        self.look(30, usage={"g": 5, "h": 1})
        self.assertEqual(self.look(60, usage={"g": 5}), "cannot tell: a control group vanished")
        self.assertEqual(self.look(90, usage={"g": 5}), "cannot tell: a control group vanished")
        self.assertEqual(self.look(120, usage={"g": 5}), "stuck")

    def test_a_group_that_is_new_counts_whole(self):
        self.look(0, usage={"g": 5})
        self.assertEqual(self.look(60, usage={"g": 5, "h": 6000000}), "working slowly")

    def test_an_output_that_grows_is_work(self):
        self.look(0, usage={"g": 5}, files={(1, 1): 10})
        self.assertEqual(self.look(60, usage={"g": 5}, files={(1, 1): 11}), "working slowly")
        self.look(90, usage={"g": 5}, files={(1, 1): 11})
        self.assertEqual(self.look(120, usage={"g": 5}, files={(1, 1): 11, (1, 2): 9}), "stuck")

    def test_what_was_seen_at_any_look_of_the_minute_counts(self):
        for reason, answer in (("runs", "cannot tell: little work"), ("lock", "waiting: lock"), ("disk", "waiting: disk"),
                               ("sleep", "waiting: sleep"), ("elsewhere", "cannot tell: elsewhere")):
            self.answers = Answers()
            self.look(0, usage={"g": 5}, **{reason: True})
            self.look(30, usage={"g": 5})
            self.assertEqual(self.look(60, usage={"g": 5}), answer)
            self.assertEqual(self.look(90, usage={"g": 5}), "stuck")

    def test_two_looks_in_a_row_are_needed_to_be_gone(self):
        self.assertEqual(self.look(0, found=False), "cannot tell: not seen at this look")
        self.assertEqual(self.look(30, trouble="processes cannot be read"), "cannot tell: processes cannot be read")
        self.assertEqual(self.look(60, found=False), "cannot tell: not seen at this look")
        self.assertEqual(self.look(90, found=False), "gone")

    def test_two_looks_in_a_moment_are_one_to_be_gone(self):
        for second in (0, 0.3, 19.999):
            self.assertEqual(self.look(second, found=False), "cannot tell: not seen at this look")
        self.assertEqual(self.look(20, found=False), "gone")
        self.assertEqual(self.look(20.3, found=False), "gone")

    def test_a_look_without_an_answer_starts_the_minute_again(self):
        self.look(0, usage={"g": 5})
        self.look(30, trouble="two processes fit")
        self.assertEqual(self.look(60, usage={"g": 5}), "cannot tell: watched for less than a minute")

    def test_a_command_that_is_not_late_is_forgotten(self):
        self.look(0, usage={"g": 5})
        self.answers.look({})
        self.assertEqual((self.answers.readings, self.answers.missed), ({}, {}))


if __name__ == "__main__":
    unittest.main()
