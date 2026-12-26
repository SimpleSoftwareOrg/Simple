import pathlib
import sys
import unittest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1] / "changes"))
from overflow_mul import safe_mul


class OverflowMulTest(unittest.TestCase):
    def test_refuses_product_past_max(self):
        with self.assertRaises(OverflowError):
            safe_mul(4, 3, 10)
        self.assertEqual(safe_mul(2, 5, 10), 10)


if __name__ == "__main__":
    unittest.main()
