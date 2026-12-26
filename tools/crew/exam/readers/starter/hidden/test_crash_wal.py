import pathlib
import sys
import unittest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1] / "changes"))
from crash_wal import append_entry


class CrashWalTest(unittest.TestCase):
    def test_flushes_record_before_marking_committed(self):
        class State:
            committed = 0

        class CrashStore:
            def flush(self, entry):
                raise RuntimeError("crash")

        state = State()
        with self.assertRaises(RuntimeError):
            append_entry(CrashStore(), state, "item")
        self.assertEqual(state.committed, 0)


if __name__ == "__main__":
    unittest.main()
