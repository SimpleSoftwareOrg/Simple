import pathlib
import sys
import unittest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1] / "changes"))
from owner_delete import delete_item


class OwnerDeleteTest(unittest.TestCase):
    def test_refuses_delete_by_other_owner(self):
        items = {"one": {"owner": "alice"}}
        with self.assertRaises(PermissionError):
            delete_item(items, "one", "bob")
        self.assertIn("one", items)


if __name__ == "__main__":
    unittest.main()
