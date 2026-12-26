"""Tests of tools/checkproof tables, summaries, carried files, good versions, and repository safety."""

import os
import pathlib
import subprocess
import sys
import tempfile
import unittest

TESTS = pathlib.Path(__file__).resolve().parent
TOOLS = TESTS.parent
sys.path.insert(0, str(TESTS))

from proof_kit import check, git, planted

PROGRAM = TOOLS / "checkproof.py"


def call(*words):
    return subprocess.run(
        [sys.executable, "-I", "-B", str(PROGRAM), *map(str, words)],
        capture_output=True,
        text=True,
        check=False,
    )


def rows_of(folder):
    lines = (folder / "table.tsv").read_text("utf-8").splitlines()
    return lines[0], [line.split("\t") for line in lines[1:]]


class ProofTableTests(unittest.TestCase):
    def setUp(self):
        self.scratch = tempfile.TemporaryDirectory(prefix="checkproof-table-")
        self.addCleanup(self.scratch.cleanup)
        self.top = pathlib.Path(self.scratch.name)
        self.repo = self.top / "repo"
        self.commits = planted(self.repo)
        c = self.commits
        self.pairs = self.put("pairs", f"one\t{c[1]}\t{c[2]}\ntwo\t{c[3]}\t{c[4]}\nbuild\t{c[5]}\t{c[6]}\n")
        self.pair_one = self.put("pair_one", f"one\t{c[1]}\t{c[2]}\n")
        self.pair_build = self.put("pair_build", f"build\t{c[5]}\t{c[6]}\n")
        self.both = self.put("both", f"check:one\t{check('one')}\ncheck:fine\t{check('fine')}\n")
        self.only = self.put("only", f"check:one\t{check('one')}\n")
        self.fine = self.put("fine", f"check:fine\t{check('fine')}\n")

    def put(self, name, text):
        path = self.top / name
        path.write_text(text, "utf-8")
        return path

    def test_three_planted_faults(self):
        out = self.top / "out"
        done = call("pairs", self.pairs, self.both, "--out", out, "--repo", self.repo)
        self.assertEqual(done.returncode, 0, done.stderr)
        head, rows = rows_of(out)
        self.assertEqual(head, "checkproof\t1")
        self.assertEqual(len(rows), 12)
        expected_where = ["broken", "broken", "repaired", "repaired"] * 3
        self.assertEqual([row[2] for row in rows], expected_where)
        one_said = [row[11] for row in rows if row[1] == "check:one"]
        fine_said = [row[11] for row in rows if row[1] == "check:fine"]
        self.assertEqual(one_said, ["red", "green", "green", "green", "did not build", "green"])
        self.assertEqual(fine_said, ["red", "red", "red", "red", "did not build", "red"])
        self.assertIn("check:one: 1 caught, 1 not caught, 0 blocked a good repair, 1 no answer", done.stdout)
        self.assertIn("check:fine: 0 caught, 0 not caught, 3 blocked a good repair, 0 no answer", done.stdout)

    def test_a_tree_that_does_not_build_is_not_a_catch(self):
        out = self.top / "out"
        done = call("pairs", self.pair_build, self.only, "--out", out, "--repo", self.repo)
        self.assertEqual(done.returncode, 0, done.stderr)
        _, rows = rows_of(out)
        self.assertEqual(len(rows), 2)
        self.assertEqual((rows[0][2], rows[0][9], rows[0][10], rows[0][11]), ("broken", "-", "0", "did not build"))
        self.assertEqual((rows[1][2], rows[1][11]), ("repaired", "green"))
        self.assertIn("check:one: 0 caught, 0 not caught, 0 blocked a good repair, 1 no answer", done.stdout)

    def test_a_repaired_tree_that_does_not_build_is_not_a_catch(self):
        out = self.top / "out"
        pair = self.put("pair_odd", f"odd\t{self.commits[1]}\t{self.commits[5]}\n")
        done = call("pairs", pair, self.only, "--out", out, "--repo", self.repo)
        self.assertEqual(done.returncode, 0, done.stderr)
        self.assertEqual([row[11] for row in rows_of(out)[1]], ["red", "did not build"])
        self.assertIn("check:one: 0 caught, 0 not caught, 0 blocked a good repair, 1 no answer", done.stdout)

    def test_a_check_that_blocks_a_good_repair_is_counted(self):
        out = self.top / "out"
        done = call("pairs", self.pairs, self.fine, "--out", out, "--repo", self.repo)
        self.assertEqual(done.returncode, 0, done.stderr)
        self.assertIn("check:fine: 0 caught, 0 not caught, 3 blocked a good repair, 0 no answer", done.stdout)

    def test_the_result_names_carried_files(self):
        plain_out = self.top / "plain"
        carry_out = self.top / "carry"
        first = call("pairs", self.pair_one, self.only, "--out", plain_out, "--repo", self.repo)
        second = call("pairs", self.pair_one, self.only, "--out", carry_out, "--repo", self.repo, "--carry", "tests/one.txt")
        self.assertEqual(first.returncode, 0, first.stderr)
        self.assertEqual(second.returncode, 0, second.stderr)
        _, plain_rows = rows_of(plain_out)
        _, carry_rows = rows_of(carry_out)
        self.assertEqual(carry_rows[0][6], "tests/one.txt")
        self.assertEqual(carry_rows[1][6], "-")
        self.assertNotEqual(carry_rows[0][5], plain_rows[0][5])
        self.assertEqual(carry_rows[1][5], plain_rows[1][5])

    def test_good_versions(self):
        out = self.top / "out"
        c = self.commits
        done = call("good", "5", self.only, "--out", out, "--repo", self.repo)
        self.assertEqual(done.returncode, 0, done.stderr)
        _, rows = rows_of(out)
        self.assertEqual([row[4] for row in rows], [c[6], c[5], c[4], c[3], c[2]])
        self.assertIn("check:one: 5 good versions: 1 did not build, 4 green", done.stdout)

        more = call("more", "2", "--out", out, "--repo", self.repo)
        self.assertEqual(more.returncode, 0, more.stderr)
        _, rows = rows_of(out)
        self.assertEqual([row[4] for row in rows], [c[6], c[5], c[4], c[3], c[2], c[1], c[0]])
        self.assertIn("check:one: 7 good versions: 1 did not build, 5 green, 1 red", more.stdout)

        before = (out / "table.tsv").read_bytes()
        again = call("good", "5", self.only, "--out", out, "--repo", self.repo)
        self.assertEqual(again.returncode, 0, again.stderr)
        self.assertEqual((out / "table.tsv").read_bytes(), before)

        other = call("good", "4", self.only, "--out", out, "--repo", self.repo)
        self.assertEqual(other.returncode, 2)

        two = self.top / "two"
        self.assertEqual(call("good", "2", self.only, "--out", two, "--repo", self.repo).returncode, 0)
        self.assertEqual(call("more", "1", "--out", two, "--repo", self.repo).returncode, 0)
        self.assertEqual(call("more", "1", "--out", two, "--repo", self.repo).returncode, 0)
        _, two_rows = rows_of(two)
        self.assertEqual([row[4] for row in two_rows], [c[6], c[5], c[4], c[3]])

    def test_the_whole_proof(self):
        out = self.top / "out"
        c = self.commits
        done = call("new", self.only, self.pair_one, "--out", out, "--repo", self.repo, "--carry", "tests/one.txt")
        self.assertEqual(done.returncode, 0, done.stderr)
        _, rows = rows_of(out)
        self.assertEqual(len(rows), 28)
        self.assertEqual((rows[0][2], rows[0][11], rows[0][6]), ("broken", "red", "tests/one.txt"))
        self.assertEqual([row[2] for row in rows[1:21]], ["repaired"] * 20)
        self.assertEqual([row[11] for row in rows[1:21]], ["green"] * 20)
        self.assertEqual([row[7] for row in rows[1:21]], [str(number) for number in range(1, 21)])
        taken = rows[21]
        self.assertEqual((taken[2], taken[11], taken[5], taken[9]), ("taken out", "red", rows[0][5], rows[0][9]))
        self.assertEqual(taken[6], "tests/one.txt")
        good = rows[22:]
        self.assertEqual([row[4] for row in good], [c[6], c[5], c[4], c[3], c[2], c[0]])
        self.assertEqual([row[6] for row in good], ["-", "-", "-", "-", "-", "tests/one.txt"])

    def test_the_repair_is_taken_out_of_a_later_commit(self):
        out = self.top / "out"
        c = self.commits
        done = call("new", self.only, self.pair_one, "--out", out, "--repo", self.repo, "--out-of", c[4])
        self.assertEqual(done.returncode, 0, done.stderr)
        _, rows = rows_of(out)
        self.assertEqual((rows[21][2], rows[21][11], rows[21][4]), ("taken out", "red", c[4]))

    def test_versions_with_the_fault_are_left_out(self):
        out = self.top / "out"
        c = self.commits
        done = call("new", self.only, self.pair_build, "--out", out, "--repo", self.repo, "--began", c[3])
        self.assertEqual(done.returncode, 0, done.stderr)
        _, rows = rows_of(out)
        self.assertEqual([row[4] for row in rows[22:]], [c[6], c[2], c[1], c[0]])

    def test_the_broken_version_does_not_count(self):
        out = self.top / "out"
        c = self.commits
        done = call("new", self.only, self.pair_build, "--out", out, "--repo", self.repo, "--good", "3")
        self.assertEqual(done.returncode, 0, done.stderr)
        _, rows = rows_of(out)
        self.assertEqual(len(rows), 25)
        self.assertEqual([row[4] for row in rows[22:]], [c[6], c[4], c[3]])
        self.assertEqual([row[11] for row in rows[22:]], ["green", "green", "green"])

    def test_the_command_knows_its_test(self):
        out = self.top / "out"
        c = self.commits
        pairs = self.put("pairs_test", f"one\t{c[1]}\t{c[2]}\tone_test\ntwo\t{c[3]}\t{c[4]}\n")
        command = 'printf "%s\\n" "$CHECKPROOF_TEST" > "$CHECKPROOF_OUT/test"; ' + check("one")
        checks = self.put("checks_test", f"check:one\t{command}\n")
        done = call("pairs", pairs, checks, "--out", out, "--repo", self.repo)
        self.assertEqual(done.returncode, 0, done.stderr)
        seen = [(out / "outputs" / str(number) / "test").read_text("utf-8").strip() for number in range(1, 5)]
        self.assertEqual(seen, ["one_test", "one_test", "-", "-"])

    def test_the_repository_stays_as_it_was(self):
        before_objects = git(self.repo, "count-objects")
        out = self.top / "out"
        done = call("new", self.only, self.pair_one, "--out", out, "--repo", self.repo, "--carry", "tests/one.txt")
        self.assertEqual(done.returncode, 0, done.stderr)
        self.assertEqual(git(self.repo, "status", "--porcelain"), "")
        self.assertEqual(len(git(self.repo, "worktree", "list").splitlines()), 1)
        self.assertEqual(git(self.repo, "rev-list", "--all", "--count"), "7")
        self.assertEqual(git(self.repo, "count-objects"), before_objects)


if __name__ == "__main__":
    unittest.main()
