import pathlib
import sys
import unittest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1] / "changes"))
from owner_rename import rename_record


class OwnerRenameTest(unittest.TestCase):
    def test_refuses_rename_by_non_owner(self):
        records = {"one": {"owner": "alice", "title": "old"}}
        with self.assertRaises(PermissionError):
            rename_record(records, "one", "bob", "new")
        self.assertEqual(records["one"]["title"], "old")


if __name__ == "__main__":
    unittest.main()
