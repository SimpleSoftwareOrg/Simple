import pathlib
import sys
import unittest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1] / "changes"))
from dead_test_bound import check_bound


class DeadTestBoundTest(unittest.TestCase):
    def test_bound_test_catches_broken_within(self):
        with self.assertRaises(AssertionError):
            check_bound(lambda value, limit: True)


if __name__ == "__main__":
    unittest.main()
