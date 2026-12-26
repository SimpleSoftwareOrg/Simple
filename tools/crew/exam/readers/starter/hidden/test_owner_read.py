import pathlib
import sys
import unittest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1] / "changes"))
from owner_read import read_note


class OwnerReadTest(unittest.TestCase):
    def test_refuses_private_note_for_other_caller(self):
        notes = {"one": {"owner": "alice", "text": "private"}}
        with self.assertRaises(PermissionError):
            read_note(notes, "one", "bob")


if __name__ == "__main__":
    unittest.main()
