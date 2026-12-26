import pathlib
import sys
import unittest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1] / "changes"))
from limit_page import take_until_limit


class LimitPageTest(unittest.TestCase):
    def test_stops_before_limit_index(self):
        self.assertEqual(take_until_limit(["a", "b", "c", "d"], 2), ["a", "b"])


if __name__ == "__main__":
    unittest.main()
