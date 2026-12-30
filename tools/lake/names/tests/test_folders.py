"""python3 -B tools/lake/names/tests/test_folders.py -v: each folder of a places table really defines the catalog of its row."""

import pathlib
import re
import unittest

# reads: lib/rt/evdecl/src systems/demo_front/mcp/catalog systems/demo_kiosk systems/demo_tally

HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parents[3]
ROW = re.compile(r'\{&(\w+), "([a-z0-9_/]+)"\}')


class Folders(unittest.TestCase):
    def test_every_folder_defines_its_catalog(self):
        tables = sorted((HERE.parent / "src").glob("names_*_places.c"))
        self.assertTrue(tables)
        for table in tables:
            rows = ROW.findall(table.read_text(encoding="ascii"))
            self.assertTrue(rows, table.name)
            for catalog, folder in rows:
                sources = [*(ROOT / folder).glob("*.c"), *(ROOT / folder / "src").glob("*.c")]
                found = any("const ev_catalog %s = {" % catalog in source.read_text(encoding="utf-8") for source in sources)
                self.assertTrue(found, "%s: %s does not define %s" % (table.name, folder, catalog))


if __name__ == "__main__":
    unittest.main()
