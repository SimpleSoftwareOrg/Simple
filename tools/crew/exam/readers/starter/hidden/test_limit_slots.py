import pathlib
import sys
import unittest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1] / "changes"))
from limit_slots import can_add_slot


class LimitSlotsTest(unittest.TestCase):
    def test_refuses_slot_at_limit(self):
        self.assertFalse(can_add_slot(3, 3))
        self.assertTrue(can_add_slot(2, 3))


if __name__ == "__main__":
    unittest.main()
