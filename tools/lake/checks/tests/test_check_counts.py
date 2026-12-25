import collections
import os
import pathlib
import sys
import time
import unittest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
from checks_kit import BOX, DAY, FIELDS, HOUR, LINE, PROJECT, VERSION, Home, asked, checks, invented, list_line, plain_figures, ran

RED, GREEN = ran(said="red"), ran()
OTHER_VERSION = "12" * 32


class CheckCounts(Home):
    def test_a_hundred_thousand_rows(self):
        questions = invented(1, 3700)
        self.assertEqual(sum(len(each.lines) for each in questions), 103738)
        self.known(*[list_line(name) for name in sorted({line[0] for each in questions for line in each.lines})])
        self.store(*questions)
        plain = plain_figures(questions)
        got = {(parts[0], int(parts[-2])): dict(zip(FIELDS, map(int, parts[2:]))) for parts in (line.split("\t") for line in self.counts())}
        want = {(checks.number_of(PROJECT, name), corner): row for (name, _, corner), row in plain.items()}
        self.assertEqual(set(got), set(want))
        for key, row in want.items():
            for field in FIELDS[:-2]:
                self.assertEqual(got[key][field], row[field], (key, field))
        totals = sum(plain.values(), collections.Counter())
        expected = {"reds": 11970, "catches": 684, "false_alarms": 1236, "unsteady": 833, "given_up": 7617,
                    "runs": 50034, "left_out": 4968, "not_run": 4909, "wait_ms": 24997708}
        for field, value in expected.items():
            self.assertEqual(totals[field], value, field)

    def test_the_line_of_a_check(self):
        self.store(
            asked(0, ran(wait="-"), ran(LINE, said="did not build", cpu="-", wait="-")),
            asked(1, ran(wait="0", cpu="-"), ran(LINE, said="left out", cpu="-", wait="-")),
            asked(2, ran(wait="5", corner="-")),
            asked(3, GREEN, place="before good"),
            asked(4, GREEN, place="trial of old code"),
        )
        short = VERSION[:16]
        expected = [
            f"33d164c362dd4a75\t{short}\t10\t5\t1\t0\t0\t0\t0\t0\t0\t0\t1\t1\t20600\t20600\t1\t1",
            f"33d164c362dd4a75\t{short}\t10\t1\t2\t0\t0\t0\t0\t0\t0\t0\t1\t1\t20600\t20600\t2\t1",
            f"497ed67a68b1a5ec\t{short}\t0\t0\t0\t0\t0\t0\t0\t0\t1\t1\t0\t0\t0\t0\t2\t1",
        ]
        self.assertEqual(self.counts(), expected)
        self.assertEqual(self.said, "counts\t3\t0\t1\t20600\t20600\n")

    def test_the_order_is_by_number(self):
        names = ("check:structure", BOX, "lib/fmt/line:line_fuzz")
        self.known(*map(list_line, names))
        self.store(asked(0, *map(ran, names)), asked(1, ran(corner="10")))
        order = [(line[:16], line.split("\t")[-2]) for line in self.counts()]
        self.assertEqual(order, [("f03389ac3b2b365a", "2"), ("33d164c362dd4a75", "2"), ("33d164c362dd4a75", "10"), ("c0c3ef5d07bdccf6", "2")])

    def test_only_this_project_and_version(self):
        self.store(asked(0, GREEN), asked(1, RED, project="other"), asked(2, RED, project="-"))
        expected = [f"33d164c362dd4a75\t{VERSION[:16]}\t10\t20\t1\t0\t0\t0\t0\t0\t0\t0\t1\t1\t20600\t20600\t2\t1"]
        self.assertEqual(self.counts(), expected)
        self.assertEqual(self.said, "counts\t1\t0\t1\t20600\t20600\nchecks: 1 questions name no project and are in no total for the book\n")
        self.setUp()
        self.store(asked(0, GREEN), asked(1, ran(version=OTHER_VERSION)), asked(2, ran(version="-")))
        self.assertEqual(self.counts(), expected)

    def test_totals_that_were_not_taken_come_again(self):
        self.store(asked(0, GREEN))
        first = self.counts()
        self.assertEqual(self.counts(), first)
        self.taken(first)
        self.assertEqual(self.counts(), [])
        self.assertEqual(self.said, "counts\t0\t0\t1\t20600\t20600\n")

    def test_a_version_that_comes_back_is_printed(self):
        self.store(asked(0, GREEN), asked(1, ran(version=OTHER_VERSION)))
        self.taken(self.counts())
        self.known(list_line(BOX, OTHER_VERSION))
        second = self.counts()
        self.assertEqual([line[:33] for line in second], [f"33d164c362dd4a75\t{OTHER_VERSION[:16]}"])
        self.taken(second)
        self.known(list_line(BOX))
        self.assertEqual([line[:33] for line in self.counts()], [f"33d164c362dd4a75\t{VERSION[:16]}"])

    def test_two_projects_keep_their_own_lines(self):
        self.store(asked(0, GREEN), asked(1, GREEN, project="other"), asked(3 * DAY, GREEN, project="other"))
        found = []
        for _ in range(2):
            for project in (PROJECT, "other"):
                self.known(list_line(BOX, project=project))
                lines = self.counts(project=project)
                found.append((lines, self.said))
                self.taken(lines, project=project)
        short = VERSION[:16]
        expected = [
            ([f"33d164c362dd4a75\t{short}\t10\t20\t1\t0\t0\t0\t0\t0\t0\t0\t1\t1\t20600\t20600\t2\t1"], "counts\t1\t0\t1\t20600\t20603\n"),
            ([f"46087ca6a51ea982\t{short}\t20\t40\t2\t0\t0\t0\t0\t0\t0\t0\t2\t2\t20600\t20603\t2\t1"], "counts\t1\t0\t1\t20600\t20603\n"),
            ([], "counts\t0\t0\t1\t20600\t20603\n"),
            ([], "counts\t0\t0\t1\t20603\t20603\n"),
        ]
        self.assertEqual(found, expected)

    def test_a_check_that_left_the_list_is_forgotten(self):
        self.store(asked(0, GREEN), asked(1, ran(version=OTHER_VERSION)))
        self.known(list_line(BOX, OTHER_VERSION))
        self.taken(self.counts())
        self.known(list_line(LINE))
        self.taken([])
        self.known(list_line(BOX, OTHER_VERSION))
        self.assertEqual([line[:33] for line in self.counts()], [f"33d164c362dd4a75\t{OTHER_VERSION[:16]}"])

    def test_lost_lines_raise_the_series(self):
        self.store(asked(0, GREEN))
        self.taken(self.counts())
        (self.lake / "lost").write_text("2\n", encoding="utf-8")
        lines = self.counts()
        self.assertEqual([line.split("\t")[-1] for line in lines], ["3"])
        self.assertEqual(self.said, "counts\t1\t0\t3\t20600\t20600\n")

    def test_a_text_has_an_end(self):
        old_most = checks.MOST_BYTES
        self.addCleanup(setattr, checks, "MOST_BYTES", old_most)
        checks.MOST_BYTES = 100
        self.store(asked(0, GREEN, ran(LINE)), asked(1, GREEN), asked(2, GREEN))
        first = self.counts()
        self.assertEqual(len(first), 1)
        self.assertEqual(self.said, "counts\t1\t1\t1\t20600\t20600\n")
        self.taken(first)
        second = self.counts()
        self.assertEqual(len(second), 1)
        self.assertNotEqual(first, second)
        self.assertEqual(self.said, "counts\t1\t0\t1\t20600\t20600\n")

    def test_a_missing_day_that_comes_later_gives_the_same_totals(self):
        questions = [asked(0, RED), asked(20 * HOUR, RED, changed="product"), asked(26 * HOUR, RED, changed="nothing"),
                     asked(27 * HOUR, GREEN, changed="test"), asked(50 * HOUR, GREEN)]
        paths = self.day_files(questions)
        code, _ = self.call("import", paths[1], paths[2])
        self.assertEqual(code, 0, self.said)
        self.assertEqual(self.ends(), (1, 0, 1, 0, 0))
        code, lines = self.call("import", paths[0])
        self.assertEqual(code, 0, self.said)
        self.assertEqual(lines, ["2026-05-27: 2 questions, 2 lines of checks, 2 files written"])
        self.assertEqual(self.ends(), (1, 1, 0, 0, 0))
        late_counts = self.counts()
        self.setUp()
        self.store(*questions)
        self.assertEqual(self.counts(), late_counts)

    def test_a_day_without_a_run_sends_nothing(self):
        self.store(asked(0, RED), asked(1, GREEN))
        self.taken(self.counts())
        code, _ = self.call("import", *self.day_files([asked(3 * DAY)]))
        self.assertEqual(code, 0, self.said)
        self.assertEqual(self.counts(), [])
        self.assertEqual(self.said, "counts\t0\t0\t1\t20600\t20603\n")
        self.setUp()
        self.store(asked(0, RED))
        self.taken(self.counts())
        code, _ = self.call("import", *self.day_files([asked(DAY + HOUR, project="-")]))
        self.assertEqual(code, 0, self.said)
        expected = [f"33d164c362dd4a75\t{VERSION[:16]}\t10\t20\t1\t1\t0\t0\t0\t1\t0\t0\t1\t1\t20600\t20600\t2\t1"]
        self.assertEqual(self.counts(), expected)

    def test_days_are_local(self):
        old_zone = os.environ.get("TZ")
        self.addCleanup(self.restore_zone, old_zone)
        os.environ["TZ"] = "EST+5"
        time.tzset()
        self.store(asked(4 * HOUR, GREEN), asked(5 * HOUR, GREEN))
        found = self.figures()
        self.assertEqual((found["began"], found["last"]), (20599, 20600))

    def restore_zone(self, old_zone):
        if old_zone is None:
            os.environ.pop("TZ", None)
        else:
            os.environ["TZ"] = old_zone
        time.tzset()


if __name__ == "__main__":
    unittest.main()
