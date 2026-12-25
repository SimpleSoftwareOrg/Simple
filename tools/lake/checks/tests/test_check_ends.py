import pathlib
import sys
import unittest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
from checks_kit import DAY, HOUR, LINE, MINUTE, Home, asked, checks, ran

RED, GREEN, OUT = ran(said="red"), ran(), ran(said="left out", cpu="-", wait="-", why="drawn")


class CheckEnds(Home):
    def outcome(self, *questions):
        self.setUp()
        self.store(*questions)
        return self.ends()

    def test_the_five_ends_of_a_red(self):
        cases = (
            ("product", (1, 1, 0, 0, 0)),
            ("product,test", (1, 1, 0, 0, 0)),
            ("test", (1, 0, 1, 0, 0)),
            ("check or policy", (1, 0, 1, 0, 0)),
            ("exception", (1, 0, 1, 0, 0)),
            ("nothing", (1, 0, 0, 1, 0)),
            ("build file", (1, 0, 0, 0, 0)),
            ("-", (1, 0, 0, 0, 0)),
        )
        for changed, expected in cases:
            with self.subTest(changed=changed):
                self.assertEqual(self.outcome(asked(0, RED), asked(MINUTE, GREEN, changed=changed)), expected)
        self.assertEqual(self.outcome(asked(0, RED), asked(DAY + 1, ran(LINE), run="r2")), (1, 0, 0, 0, 1))

    def test_the_same_red_five_times_is_one_catch(self):
        questions = [asked(step, RED) for step in range(5)] + [asked(5, GREEN)]
        self.assertEqual(self.outcome(*questions), (1, 1, 0, 0, 0))

    def test_every_change_between_counts(self):
        cases = (("product", (1, 1, 0, 0, 0)), ("-", (1, 0, 0, 0, 0)), ("nothing", (1, 0, 1, 0, 0)))
        for changed, expected in cases:
            with self.subTest(changed=changed):
                self.assertEqual(self.outcome(asked(0, RED), asked(1, ran(LINE), changed=changed), asked(2, GREEN, changed="test")), expected)
        self.assertEqual(self.outcome(asked(0, GREEN), asked(1, RED, changed="product"), asked(2, GREEN, changed="test")), (1, 0, 1, 0, 0))

    def test_a_red_after_a_green_is_a_new_one(self):
        self.assertEqual(self.outcome(asked(0, RED), asked(1, GREEN), asked(2, RED), asked(3, GREEN)), (2, 2, 0, 0, 0))

    def test_two_findings_are_two_reds(self):
        self.assertEqual(self.outcome(asked(0, RED), asked(1, ran(said="red", key="ef" * 32)), asked(2, GREEN)), (2, 2, 0, 0, 0))

    def test_exactly_a_day_is_in_time(self):
        self.assertEqual(self.outcome(asked(0, RED), asked(DAY, GREEN)), (1, 1, 0, 0, 0))
        self.assertEqual(self.outcome(asked(0, RED), asked(DAY + 1, GREEN)), (1, 0, 0, 0, 1))
        self.assertEqual(self.outcome(asked(0, RED), asked(DAY, ran(LINE), run="r2")), (1, 0, 0, 0, 0))
        self.assertEqual(self.outcome(asked(0, RED), asked(DAY + 1, ran(LINE), run="r2")), (1, 0, 0, 0, 1))

    def test_a_day_counts_from_the_last_red(self):
        self.assertEqual(self.outcome(asked(0, RED), asked(20 * HOUR, RED), asked(40 * HOUR, GREEN)), (1, 1, 0, 0, 0))
        self.assertEqual(self.outcome(asked(0, RED), asked(30 * HOUR, RED), asked(31 * HOUR, GREEN)), (2, 1, 0, 0, 1))
        self.assertEqual(self.outcome(asked(0, RED), asked(DAY, RED), asked(DAY + 1, GREEN)), (1, 1, 0, 0, 0))

    def test_other_runs_do_not_end_a_red(self):
        self.assertEqual(self.outcome(asked(0, RED), asked(1, GREEN, run="r2")), (1, 0, 0, 0, 0))
        self.assertEqual(self.outcome(asked(0, RED, run="-"), asked(1, GREEN, run="-")), (1, 0, 0, 0, 0))

    def test_changes_of_others_do_not_count(self):
        for other in ({"run": "r2"}, {"project": "other"}, {"place": "trial of old code"}):
            with self.subTest(other=other):
                self.assertEqual(self.outcome(asked(0, RED), asked(1, ran(LINE), changed="product", **other), asked(2, GREEN, changed="test")), (1, 0, 1, 0, 0))

    def test_where_a_red_counts(self):
        cases = (("before good", (0, 0, 0, 0, 0)), ("trial of old code", (0, 0, 0, 0, 0)), ("after landing", (1, 1, 0, 0, 0)), ("-", (0, 0, 0, 0, 0)))
        for place, expected in cases:
            with self.subTest(place=place):
                self.assertEqual(self.outcome(asked(0, GREEN), asked(1, RED, place=place), asked(2, GREEN)), expected)

    def test_green_before_good_ends_a_red(self):
        self.assertEqual(self.outcome(asked(0, RED), asked(1, GREEN, place="before good")), (1, 1, 0, 0, 0))

    def test_only_green_ends_a_red(self):
        questions = (asked(0, RED), asked(1, ran(said="machine failed")), asked(2, ran(said="nothing to judge")), asked(3, OUT))
        self.assertEqual(self.outcome(*questions), (1, 0, 0, 0, 0))

    def test_a_line_stands_once_whatever_reds_are_beside_it(self):
        self.store(asked(0, RED), asked(1, RED), asked(2, RED), asked(3, OUT), asked(4, GREEN), asked(5, ran(LINE)))
        found = checks.open_figures(str(self.lake)).execute("SELECT number, said FROM red_stories ORDER BY number").fetchall()
        self.assertEqual(found, [(1, "red"), (2, "red"), (3, "red"), (4, "left out"), (5, "green")])

    def test_two_questions_in_one_moment(self):
        self.assertEqual(self.outcome(asked(0, RED), asked(0, GREEN)), (1, 1, 0, 0, 0))


if __name__ == "__main__":
    unittest.main()
