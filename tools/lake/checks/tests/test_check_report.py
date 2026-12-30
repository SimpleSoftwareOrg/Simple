import pathlib
import sys
import unittest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
from checks_kit import DAY, LINE, Home, asked, ran

GREEN, OUT = ran(), ran(said="left out", cpu="-", wait="-", why="drawn")


class CheckReport(Home):
    def sample(self):
        self.store(
            asked(0, ran(said="red", wait="30000"), ran(LINE, wait="1000")),
            asked(1, ran(wait="10000"), ran(LINE, wait="4000")),
            asked(2, OUT),
            asked(DAY, ran(said="red", wait="5000"), place="before good"),
            asked(DAY + 1, ran(wait="5000"), ran(LINE)),
        )

    def test_the_four_tables(self):
        self.sample()
        expected = [
            "# checks",
            "project\tname\tcorner\truns\treds\tcatches\tfalse_alarms\tunsteady\tgiven_up\tno_end\tleft_out\tnot_run\tcpu_s\twait_s\tshare\tat_most",
            "shop\tlib/ds/box:box_test\t2\t3\t1\t1\t0\t0\t0\t0\t1\t0\t0.0\t45.0\t90.0\t-",
            "shop\tlib/fmt/line:line_test\t2\t3\t0\t0\t0\t0\t0\t0\t0\t0\t0.0\t5.0\t10.0\t1000000",
            "# days",
            "day\tquestions\truns\treds\tcatches\tfalse_alarms\tunsteady\tgiven_up\tcpu_s\twait_s",
            "2026-05-27\t3\t4\t1\t1\t0\t0\t0\t0.0\t45.0",
            "2026-05-28\t1\t2\t0\t0\t0\t0\t0\t0.0\t5.0",
            "# late",
            "project\tname\ton_edit\tbefore_good\tafter_landing\tslips",
            "shop\tlib/ds/box:box_test\t1\t1\t0\t1",
            "# dear",
            "project\tname\tcatches\twait_s\twait_s_each",
            "shop\tlib/ds/box:box_test\t1\t45.0\t45.0",
        ]
        self.assertEqual(self.call("report"), (0, expected))

    def test_one_day(self):
        self.sample()
        expected = [
            "# checks",
            "project\tname\tcorner\truns\treds\tcatches\tfalse_alarms\tunsteady\tgiven_up\tno_end\tleft_out\tnot_run\tcpu_s\twait_s\tshare\tat_most",
            "shop\tlib/ds/box:box_test\t2\t1\t0\t0\t0\t0\t0\t0\t0\t0\t0.0\t5.0\t99.6\t1000000",
            "shop\tlib/fmt/line:line_test\t2\t1\t0\t0\t0\t0\t0\t0\t0\t0\t0.0\t0.0\t0.4\t1000000",
            "# days",
            "day\tquestions\truns\treds\tcatches\tfalse_alarms\tunsteady\tgiven_up\tcpu_s\twait_s",
            "2026-05-28\t1\t2\t0\t0\t0\t0\t0\t0.0\t5.0",
            "# late",
            "project\tname\ton_edit\tbefore_good\tafter_landing\tslips",
            "shop\tlib/ds/box:box_test\t0\t1\t0\t1",
            "# dear",
            "project\tname\tcatches\twait_s\twait_s_each",
        ]
        self.assertEqual(self.call("report", "--days", "1"), (0, expected))

    def test_the_limit_is_rounded_up(self):
        for count, expected in ((7, "428572"), (100, "30000"), (300, "10000")):
            with self.subTest(count=count):
                self.setUp()
                self.store(*[asked(step, GREEN) for step in range(count)])
                line = self.call("report")[1][2]
                self.assertEqual(line.split("\t")[-1], expected)

    def test_a_question_without_a_project_stands_in_the_report(self):
        self.store(asked(0, ran(said="red"), project="-"), asked(1, GREEN, project="-"))
        code, lines = self.call("report")
        self.assertEqual(code, 0, self.said)
        self.assertEqual(lines[2], "-\tlib/ds/box:box_test\t2\t2\t1\t1\t0\t0\t0\t0\t0\t0\t0.0\t0.0\t100.0\t-")
        self.assertEqual(lines[lines.index("# days") + 2], "2026-05-27\t2\t2\t1\t1\t0\t0\t0\t0.0\t0.0")
        self.assertEqual(lines[lines.index("# dear") + 2], "-\tlib/ds/box:box_test\t1\t0.0\t0.0")
        self.assertEqual(self.counts(), [])

    def test_zero_and_unknown_times_in_days(self):
        zero = [asked(step, ran(cpu="0", wait="0")) for step in range(1000)]
        unknown = [asked(1000 + step, ran(cpu="-", wait="-")) for step in range(1000)]
        self.store(*(zero + unknown))
        code, lines = self.call("report")
        self.assertEqual(code, 0, self.said)
        checks_row = lines[lines.index("# checks") + 2]
        days_row = lines[lines.index("# days") + 2]
        self.assertEqual(checks_row, "shop\tlib/ds/box:box_test\t2\t2000\t0\t0\t0\t0\t0\t0\t0\t0\t1.0\t1.0\t100.0\t1500")
        self.assertEqual(days_row, "2026-05-27\t2000\t2000\t0\t0\t0\t0\t0\t1.0\t1.0")


if __name__ == "__main__":
    unittest.main()
