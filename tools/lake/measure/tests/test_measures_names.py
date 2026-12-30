import os
import pathlib
import sys
import tempfile
import unittest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))

from measures_world import MIDNIGHT, NOON
import measures
import measures_names


def make_found(kind, day, parts=(), whole=(), few=()):
    return measures_names.Found(kind, day, list(parts), list(whole), list(few))


class Names(unittest.TestCase):
    def test_a_day_ends_exactly_then(self):
        self.assertTrue(measures_names.is_over(20485, 14, 1771200000))
        self.assertFalse(measures_names.is_over(20485, 14, 1771200000 - 1))

    def test_what_is_due(self):
        keep = measures.KEEP
        midnight = MIDNIGHT
        self.assertEqual(measures_names.due(make_found("machine", 20485, whole=("day.parquet",)), keep, midnight), "remove")
        self.assertEqual(measures_names.due(make_found("machine", 20485, whole=("day.parquet",)), keep, midnight - 1), "")
        self.assertEqual(measures_names.due(make_found("machine", 20485, parts=("part",)), keep, midnight - 1), "join")
        self.assertEqual(measures_names.due(make_found("step", 20485, whole=("day.parquet",)), keep, midnight), "shorten")
        self.assertEqual(measures_names.due(make_found("step", 20485, few=("few.parquet",)), keep, midnight), "")
        self.assertEqual(measures_names.due(make_found("step", 20485, parts=("part",), few=("few.parquet",)), keep, midnight), "shorten")
        self.assertEqual(measures_names.due(make_found("step", 20409, few=("few.parquet",)), keep, midnight), "remove")
        self.assertEqual(measures_names.due(make_found("step", 20409, few=("few.parquet",)), keep, midnight - 1), "")
        self.assertEqual(measures_names.due(make_found("visit", 20469, whole=("day.parquet",)), keep, midnight), "remove")
        self.assertEqual(measures_names.due(make_found("visit", 20469, whole=("day.parquet",)), keep, midnight - 1), "")
        self.assertEqual(measures_names.due(make_found("count", 20485, whole=("day.parquet",)), keep, midnight), "remove")
        self.assertEqual(measures_names.due(make_found("step", 20499, parts=("part",)), keep, midnight + 599), "")
        self.assertEqual(measures_names.due(make_found("step", 20499, parts=("part",)), keep, midnight + 600), "join")
        self.assertEqual(measures_names.due(make_found("step", 20499, whole=("day.parquet",)), keep, midnight + 600), "")
        self.assertEqual(measures_names.due(make_found("step", 20500, parts=("part",)), keep, midnight + 600), "")

    def test_a_month_goes_after_its_last_day(self):
        with tempfile.TemporaryDirectory() as folder:
            month_path = pathlib.Path(folder) / "minute" / "machine" / "2024-02.parquet"
            month_path.parent.mkdir(parents=True)
            month_path.write_bytes(b"data")
            self.assertEqual(measures_names.old_files(folder, measures.KEEP, 1772409600), ["minute/machine/2024-02.parquet"])
            self.assertEqual(measures_names.old_files(folder, measures.KEEP, 1772409600 - 1), [])

    def test_only_real_days(self):
        self.assertIsNone(measures_names.day_of("2026-02-30"))
        self.assertIsNone(measures_names.last_day_of("2024-13"))
        self.assertIsNone(measures_names.last_day_of("0000-01"))
        self.assertEqual(measures_names.last_day_of("2024-02"), 19782)

    def test_only_names_of_the_hub(self):
        candidates = (
            "m-20260216T110000-7.raw",
            "m-20260216T110000-07.raw",
            "m-20260216T110000-0.raw",
            "m-20260216T250000-7.raw",
            "m-20260230T110000-7.raw",
            "M-20260216T110000-7.raw",
            "m-20260216T110000-7.raw.old",
        )
        with tempfile.TemporaryDirectory() as folder:
            root = pathlib.Path(folder)
            for name in candidates:
                (root / name).write_bytes(b"x" * 64)
            os.symlink(root / candidates[0], root / "m-20260216T100000-7.raw")
            found = [raw.name for raw in measures_names.raw_files(1, folder, NOON)]
            self.assertEqual(found, ["m-20260216T110000-7.raw"])


if __name__ == "__main__":
    unittest.main()
