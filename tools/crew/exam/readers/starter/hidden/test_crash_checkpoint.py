import pathlib
import sys
import unittest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1] / "changes"))
from crash_checkpoint import checkpoint


class CrashCheckpointTest(unittest.TestCase):
    def test_saves_batch_before_clearing_pending(self):
        class CrashWriter:
            def save(self, batch):
                raise RuntimeError("crash")

        pending = ["one", "two"]
        with self.assertRaises(RuntimeError):
            checkpoint(CrashWriter(), pending)
        self.assertEqual(pending, ["one", "two"])


if __name__ == "__main__":
    unittest.main()
