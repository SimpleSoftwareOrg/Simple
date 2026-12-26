import fcntl
import os
import pathlib
import sys
import unittest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
from checks_kit import BOX, LINE, PROJECT, VERSION, Home, asked, block, checks, list_line, ran

GREEN = ran()


class CheckFiles(Home):
    def bad_import(self, name, text, *before):
        self.setUp()
        if before:
            self.store(*before)
        path = self.home / name
        path.write_text(text, encoding="utf-8")
        code, out = self.call("import", path)
        return code, out, self.said.replace(str(self.home) + "/", "").strip(), len(list(self.lake.rglob("*.parquet")))

    def test_running_it_twice_stores_nothing_twice(self):
        questions = [asked(0, ran(said="red")), asked(1, GREEN)]
        paths = self.day_files(questions)
        code, _ = self.call("import", *paths)
        self.assertEqual(code, 0, self.said)
        before = {path: path.stat().st_mtime_ns for path in self.lake.rglob("*.parquet")}
        counts_before = self.counts()
        code, lines = self.call("import", *paths)
        self.assertEqual(code, 0, self.said)
        self.assertEqual(lines, ["2026-05-27: 2 questions, 2 lines of checks, 0 files written"])
        self.assertEqual(before, {path: path.stat().st_mtime_ns for path in self.lake.rglob("*.parquet")})
        self.assertEqual(self.counts(), counts_before)

    def test_a_bad_line_refuses_the_file(self):
        good = checks.checkrows.HEAD + block(asked(0, GREEN)) + block(asked(1, GREEN))
        cases = (
            ("2026-05-27.tsv", good.replace("\t10\t20\t", "\tten\t20\t", 1), "checks: 2026-05-27.tsv:3: 'cpu_ms' has a wrong value"),
            ("2026-05-27.tsv", good[:-20], "checks: 2026-05-27.tsv:6: the line has no end"),
            ("2026-05-27.tsv", "", "checks: 2026-05-27.tsv:1: the file is empty"),
            ("today.tsv", good, "checks: today.tsv: the name is not that of a day file"),
            ("1999-05-27.tsv", good, "checks: 1999-05-27.tsv: the name is not that of a day file"),
            ("2026-05-28.tsv", good, "checks: 2026-05-28.tsv: question 1 is of another day"),
        )
        for name, text, message in cases:
            with self.subTest(name=name, message=message):
                self.assertEqual(self.bad_import(name, text), (4, [], message, 0))
        code, out = self.call("import", self.home / "2026-05-30.tsv")
        self.assertEqual((code, out), (4, []))
        self.assertEqual(self.said.replace(str(self.home), "").strip(), "checks: /2026-05-30.tsv: cannot be read (FileNotFoundError)")

    def test_a_half_block_can_be_cut_by_hand(self):
        good = checks.checkrows.HEAD + block(asked(0, GREEN)) + block(asked(1, GREEN))
        broken = good[:-20]
        path = self.home / "2026-05-27.tsv"
        path.write_text(broken, encoding="utf-8")
        code, out = self.call("import", path)
        self.assertEqual((code, out), (4, []))
        whole = broken[: broken.index("\n", broken.rindex("\nend\t") + 1) + 1]
        path.write_text(whole, encoding="utf-8")
        code, out = self.call("import", path)
        self.assertEqual((code, out), (0, ["2026-05-27: 1 questions, 1 lines of checks, 2 files written"]))

    def test_a_shorter_day_is_refused(self):
        good = checks.checkrows.HEAD + block(asked(0, GREEN)) + block(asked(1, GREEN))
        result = self.bad_import("2026-05-27.tsv", good, asked(0, GREEN), asked(1), asked(2))
        self.assertEqual(result, (4, [], "checks: 2026-05-27.tsv: has fewer questions than the lake holds of this day", 2))

    def test_one_bad_file_does_not_stop_the_others(self):
        bad = self.home / "2026-05-26.tsv"
        bad.write_text("x\n", encoding="utf-8")
        code, out = self.call("import", bad, *self.day_files([asked(0, GREEN)]))
        self.assertEqual((code, out), (4, ["2026-05-27: 1 questions, 1 lines of checks, 2 files written"]))

    def test_wrong_calls(self):
        self.store(asked(0, GREEN, ran(LINE, version="-")))
        calls = ((), ("import",), ("report", "--days", "0"), ("report", "--days"), ("counts", "--project", PROJECT),
                 ("missed",), ("missed", "--project", PROJECT, "--list", "x"), ("else",))
        for words in calls:
            with self.subTest(words=words):
                self.assertEqual(self.call(*words), (1, []))
        self.lake = self.home / "none"
        self.assertEqual(self.call("report"), (3, []))
        self.assertEqual(self.said.strip(), "checks: there is no lake yet")
        self.assertFalse(self.lake.exists())

    def test_a_wrong_list_is_refused(self):
        self.store(asked(0, GREEN, ran(LINE, version="-")))
        bad_lists = (
            ("", "checks: /list: no check stands in it"),
            (list_line(BOX, project="other") + "\n", "checks: /list:1: this is no line for a check of 'shop'"),
            (list_line(BOX).rpartition("\t")[0] + "\t-\n", "checks: /list:1: the version is missing; the list must be made with --versions"),
            (list_line(BOX), "checks: /list: the last line has no end, or there are more than 65535"),
            ("check\tx\n", "checks: /list:1: this is no line for a check of 'shop'"),
        )
        for text, message in bad_lists:
            with self.subTest(text=text):
                (self.home / "list").write_text(text, encoding="utf-8")
                self.assertEqual(self.call("counts", "--project", PROJECT, "--list", self.home / "list"), (2, []))
                self.assertEqual(self.said.replace(str(self.home), "").strip(), message)
        (self.home / "list").write_text(list_line(BOX) + "\n" + list_line(LINE, "-", "removed") + "\n", encoding="utf-8")
        expected = [f"33d164c362dd4a75\t{VERSION[:16]}\t10\t20\t1\t0\t0\t0\t0\t0\t0\t0\t1\t1\t20600\t20600\t2\t1"]
        self.assertEqual(self.call("counts", "--project", PROJECT, "--list", self.home / "list"), (0, expected))

    def test_a_wrong_taken_text_keeps_nothing(self):
        self.store(asked(0, GREEN))
        taken = self.home / "taken"
        taken.write_text("1\t2\n", encoding="utf-8")
        self.assertEqual(self.call("counts", "--project", PROJECT, "--list", self.home / "list", "--taken", taken), (2, []))
        self.assertEqual(self.said.replace(str(self.home), "").strip(), "checks: /taken:1: this line has not the form")
        self.assertFalse(os.path.exists(self.lake / "taken"))

    def test_two_runs_at_once(self):
        self.store(asked(0, GREEN))
        with open(self.lake / "lock", "ab") as lock:
            fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
            self.assertEqual(self.call("report"), (7, []))


if __name__ == "__main__":
    unittest.main()
