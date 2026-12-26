import pathlib
import sys
import unittest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1] / "changes"))
from overflow_add import safe_add


class OverflowAddTest(unittest.TestCase):
    def test_refuses_addition_past_max(self):
        with self.assertRaises(OverflowError):
            safe_add(9, 2, 10)
        self.assertEqual(safe_add(8, 2, 10), 10)


if __name__ == "__main__":
    unittest.main()
