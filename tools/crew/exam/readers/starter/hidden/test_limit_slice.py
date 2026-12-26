import pathlib
import sys
import unittest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1] / "changes"))
from limit_slice import cut_text


class LimitSliceTest(unittest.TestCase):
    def test_cuts_at_exact_limit(self):
        self.assertEqual(cut_text("abcd", 3), "abc")


if __name__ == "__main__":
    unittest.main()
