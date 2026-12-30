import pathlib
import sys
import unittest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
from checks_kit import DAY, VERSION, Home, asked, ran

RED, GREEN, OUT = ran(said="red"), ran(), ran(said="left out", cpu="-", wait="-", why="drawn")


class CheckSlips(Home):
    def trees(self, *questions):
        self.setUp()
        self.store(*questions)
        return [line.split("\t")[2][-1] for line in self.missed()]

    def test_a_check_left_out_and_red_later_is_a_miss(self):
        self.store(asked(0, OUT), asked(1, RED, place="before good"), asked(2, RED, place="before good"))
        lines = self.missed()
        tree = "0" * 63 + "2"
        self.assertEqual(lines, [f"33d164c362dd4a75\t{VERSION[:16]}\t{tree}\t3\t2\t20600\t1"])
        self.assertEqual(self.said, "missed\t1\t0\n")
        self.assertEqual(self.trees(asked(0, OUT), asked(1, RED)), ["2"])

    def test_what_is_no_slip(self):
        cases = (
            (asked(0, OUT), asked(1, GREEN), asked(2, RED)),
            (asked(0, OUT, place="before good"), asked(1, RED)),
            (asked(0, OUT), asked(1, RED, run="r2")),
            (asked(0, OUT, run="-"), asked(1, RED, run="-")),
            (asked(0, OUT), asked(1, RED, tree="-")),
            (asked(0, OUT), asked(1, RED, place="trial of old code")),
        )
        for questions in cases:
            with self.subTest(questions=questions):
                self.assertEqual(self.trees(*questions), [])

    def test_a_failed_run_between_changes_nothing(self):
        self.assertEqual(self.trees(asked(0, OUT), asked(1, ran(said="machine failed")), asked(2, RED)), ["3"])

    def test_a_pair_stands_once(self):
        tree = "7" * 64
        self.assertEqual(self.trees(asked(0, OUT), asked(1, RED, tree=tree), asked(2, OUT, run="r2"), asked(3, RED, run="r2", tree=tree)), ["7"])

    def test_unknown_version_and_corner(self):
        self.store(asked(0, OUT), asked(1, ran(said="red", version="-", corner="-")))
        tree = "0" * 63 + "2"
        self.assertEqual(self.missed(), [f"33d164c362dd4a75\t{'0' * 16}\t{tree}\t3\t0\t20600\t1"])

    def test_slips_that_were_taken_do_not_come_again(self):
        self.store(asked(0, OUT), asked(1, RED, place="before good"))
        first = self.missed()
        self.assertEqual(self.missed(), first)
        self.taken(first, "missed")
        self.assertEqual(self.missed(), [])

    def test_first_slip_wins_on_same_tree(self):
        tree_one, tree_two, tree_three = "9" * 64, "8" * 64, "6" * 64
        cases = (
            ((0, 1, "ff" * 32, 5 * DAY, 5 * DAY + 1, "00" * 32, tree_one), f"33d164c362dd4a75\t{'f' * 16}\t{tree_one}\t3\t2\t20600\t1"),
            ((0, 1, VERSION, 2, 3, VERSION, tree_two), f"33d164c362dd4a75\t{VERSION[:16]}\t{tree_two}\t3\t2\t20600\t1"),
            ((10, 10, VERSION, 10, 10, VERSION, tree_three), f"33d164c362dd4a75\t{VERSION[:16]}\t{tree_three}\t3\t2\t20600\t1"),
        )
        for (out_one, red_one, ver_one, out_two, red_two, ver_two, tree), expected in cases:
            with self.subTest(expected=expected):
                self.setUp()
                self.store(
                    asked(out_one, OUT),
                    asked(red_one, ran(said="red", version=ver_one, corner="2"), tree=tree),
                    asked(out_two, OUT, run="r2"),
                    asked(red_two, ran(said="red", version=ver_two, corner="1"), run="r2", tree=tree),
                )
                self.assertEqual(self.missed(), [expected])


if __name__ == "__main__":
    unittest.main()
