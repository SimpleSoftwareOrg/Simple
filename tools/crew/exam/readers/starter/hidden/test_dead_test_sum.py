import pathlib
import sys
import unittest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1] / "changes"))
from dead_test_sum import check_sum


class DeadTestSumTest(unittest.TestCase):
    def test_sum_test_catches_broken_total(self):
        with self.assertRaises(AssertionError):
            check_sum(lambda values: 0)


if __name__ == "__main__":
    unittest.main()
