"""Tests of tools/checks/known.py: each rule of the three tables has a red and a green case, on small invented trees."""

import contextlib
import datetime
import hashlib
import importlib.util
import io
import os
import pathlib
import shutil
import subprocess
import sys
import tempfile
import unittest
import unittest.mock

HERE = pathlib.Path(__file__).resolve()
SPEC = importlib.util.spec_from_file_location("known", HERE.parents[1] / "known.py")
known = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(known)

TABLE = "check\tcaught by\n"
PROOF = hashlib.sha256(TABLE.encode()).hexdigest()
LINES = (
    "check:structure\tgate\tnone\talways\t-\tFunctions stay short.",
    "check:evlock-lint\thouse\told_logs\talways\t-\tCatalogs can be locked.",
    "*:*\ttest\tnone\talways\t-\tOne module.",
    "*:*_lock_test\tlock\told_logs\talways\t-\tEvents are locked.",
)
FILES = {
    "gate/gate/order.txt": "structure\nclone\n",
    "gate/ctest/BUCK": 'c_test(name = "gate_own_test")\n',
    "lib/ds/alpha/BUCK": 'c_test(name = "order_test", srcs = [])\nc_fuzz(name = "alpha_fuzz")\nc_library(name = "alpha")\n',
    "systems/shop/list/BUCK": 'c_test(\n    name = "list_lock_test",\n)\n',
    "tools/evlock.py": "",
    "tools/wave5-check.sh": 'run_check python3 "$tools/evlock.py" lint\n',
    "tools/checks/stage.tsv": "record\t2026-12-26\n",
    "tools/checks/corners.tsv": "# number\tpath\n1\t.\there\n2\tlib/ds\there\n3\tsystems/shop\there\n4\ttools/checks\there\n",
    "tools/checks/gone.tsv": "# how many\tday\n",
}
GIT = {"GIT_CONFIG_GLOBAL": os.devnull, "GIT_CONFIG_NOSYSTEM": "1", "GIT_AUTHOR_NAME": "fixture", "GIT_AUTHOR_EMAIL": "fixture@example.invalid",
       "GIT_COMMITTER_NAME": "fixture", "GIT_COMMITTER_EMAIL": "fixture@example.invalid"}


class TreeTest(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.root = pathlib.Path(folder.name).resolve() / "tree"
        for name, text in FILES.items():
            self.write(name, text)
        self.known(*LINES)
        self.write(f"tools/checks/proofs/{PROOF}.tsv", TABLE)

    def write(self, name, text):
        path = self.root / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(text, encoding="utf-8")
        return path

    def known(self, *lines):
        self.write("tools/checks/known.tsv", "# name\n" + "\n".join(lines) + "\n")

    def run_known(self, *words):
        out = io.StringIO()
        with contextlib.redirect_stdout(out):
            code = known.main(["--root", str(self.root), *words])
        return code, out.getvalue().splitlines()

    def assert_red(self, *texts):
        code, lines = self.run_known("check")
        self.assertEqual((code, lines), (1, list(texts)))

    def assert_green(self):
        code, lines = self.run_known("check")
        self.assertEqual((code, lines), (0, [f"known.py: {self.count()} lines, 3 tests, 2 checks of the gate: good"]))

    def count(self):
        return len(known.known_lines(self.root)[0])


class KnownTest(TreeTest):
    def test_a_good_tree_is_green(self):
        self.assert_green()

    def test_a_line_that_names_nothing_is_red(self):
        self.known(*LINES, "lib/ds/alpha:gone_test\ttest\tnone\talways\t-\tNothing.", "*:*_border_test\tborder\tnone\talways\t-\tNothing.",
                   "check:struct\tgate\tnone\talways\t-\tNothing.", "check:evborders\thouse\tnone\talways\t-\tNothing.")
        self.assert_red(*(f"tools/checks/known.tsv:{number}: '{name}' names nothing that exists"
                          for number, name in ((6, "lib/ds/alpha:gone_test"), (7, "*:*_border_test"), (8, "check:struct"), (9, "check:evborders"))))

    def test_a_house_rule_must_be_called(self):
        self.write("tools/wave5-check.sh", 'run_check python3 "$tools/other.py" lint\n# "$tools/evlock.py" lint\n')
        self.assert_red("tools/checks/known.tsv:3: 'check:evlock-lint' names nothing that exists")
        self.write("tools/wave5-check.sh", FILES["tools/wave5-check.sh"])
        (self.root / "tools/evlock.py").unlink()
        self.assert_red("tools/checks/known.tsv:3: 'check:evlock-lint' names nothing that exists")

    def test_a_house_rule_is_called_with_its_word(self):
        self.known(*LINES, "check:evlock-lnt\thouse\told_logs\talways\t-\tA word that nobody calls.")
        self.assert_red("tools/checks/known.tsv:6: 'check:evlock-lnt' names nothing that exists")

    def test_unknown_words_are_red(self):
        self.known(*LINES, "lib/ds/alpha:order_test\ttest\tsafety\tsometimes\t-\t ")
        self.assert_red("tools/checks/known.tsv:6: unknown group 'safety'", "tools/checks/known.tsv:6: unknown state 'sometimes'",
                        "tools/checks/known.tsv:6: says not what it guards")

    def test_an_unknown_kind_is_red(self):
        self.known(*LINES, "lib/ds/alpha:order_test\ttset\tnone\talways\t-\tThe order.")
        self.assert_red("tools/checks/known.tsv:6: unknown kind 'tset'")

    def test_a_name_must_fit_its_kind(self):
        self.known(*LINES, "check:clone\ttest\tnone\talways\t-\tA copy.")
        self.assert_red("tools/checks/known.tsv:6: the name does not fit the kind 'test'", "tools/checks/known.tsv:6: 'check:clone' names nothing that exists")

    def test_a_line_with_five_columns_or_twice_is_red(self):
        self.known(*LINES, LINES[2], "check:clone\tgate\tnone\talways\tA copy.")
        self.assert_red("tools/checks/known.tsv:7: 5 columns, 6 are needed", "tools/checks/known.tsv:6: this name has a line already")

    def test_removed_needs_a_proof_and_one_name(self):
        self.known(*LINES, "lib/ds/alpha:order_test\ttest\tnone\tremoved\t-\tThe order.")
        self.assert_red("tools/checks/known.tsv:6: 'removed' without the SHA-256 of a proof")
        self.known(*LINES, f"*:*_test\ttest\tnone\tremoved\t{PROOF}\tThe order.")
        self.assert_red("tools/checks/known.tsv:6: 'removed' needs one exact name, no pattern")
        self.known(*LINES, f"lib/ds/alpha:order_test\ttest\tnone\talways\t{PROOF}\tThe order.")
        self.assert_red("tools/checks/known.tsv:6: a proof belongs only to 'removed'")

    def test_a_removed_check_may_be_gone(self):
        self.known(*LINES, f"lib/ds/alpha:old_test\ttest\tnone\tremoved\t{PROOF}\tThe order.")
        self.assert_green()

    def test_the_table_of_a_proof_lies_beside(self):
        self.known(*LINES, f"lib/ds/alpha:old_test\ttest\tnone\tremoved\t{PROOF}\tThe order.")
        self.write(f"tools/checks/proofs/{PROOF}.tsv", TABLE + "one line more\n")
        self.assert_red("tools/checks/known.tsv:6: the file of its proof has another SHA-256")
        (self.root / f"tools/checks/proofs/{PROOF}.tsv").unlink()
        self.assert_red(f"tools/checks/known.tsv:6: its proof is not there: tools/checks/proofs/{PROOF}.tsv")

    def test_a_name_has_at_most_160_bytes(self):
        others = 'c_fuzz(name = "alpha_fuzz")\n'
        self.write("lib/ds/alpha/BUCK", f'c_test(name = "{"a" * 147}")\n' + others)
        self.assert_green()
        for name in ("a" * 148, "\u00e9" + "a" * 146):
            self.write("lib/ds/alpha/BUCK", f'c_test(name = "{name}")\n' + others)
            self.assert_red(f"'lib/ds/alpha:{name}': 161 bytes, at most 160 are allowed")

    def test_the_number_0_is_red(self):
        with unittest.mock.patch.object(known, "number_of", lambda name: ("0" if name == "check:clone" else "1") * 16):
            self.assert_red("'check:clone': its number is 0, and that means no check")


class StageTest(TreeTest):
    def stage(self, text):
        self.write("tools/checks/stage.tsv", text)

    def test_the_stages_follow_each_other(self):
        self.stage("record\t2026-12-26\nrepair\t2027-01-25\nadd\t2027-01-25\nswitch\t2027-02-01\n")
        self.assert_green()
        self.stage("record\t2026-12-26\nadd\t2027-02-01\n")
        self.assert_red("tools/checks/stage.tsv:2: 'repair' must stand here")

    def test_a_fifth_stage_is_red(self):
        self.stage("record\t2026-12-26\nrepair\t2027-01-25\nadd\t2027-01-25\nswitch\t2027-02-01\nlater\tx\n")
        self.assert_red("tools/checks/stage.tsv: one to four stages are needed, not 5")

    def test_recording_lasts_thirty_days(self):
        self.stage("record\t2026-12-26\nrepair\t2027-01-24\n")
        self.assert_red("tools/checks/stage.tsv:2: 'repair' began too early")

    def test_a_day_goes_never_back(self):
        self.stage("record\t2026-12-26\nrepair\t2027-02-01\nadd\t2027-01-31\n")
        self.assert_red("tools/checks/stage.tsv:3: 'add' began too early")

    def test_a_stage_needs_a_real_day(self):
        for text in ("record\n", "record\t2026-02-30\n", "record\t26.12.2026\n", "record\t20261226\n"):
            self.stage(text)
            self.assert_red("tools/checks/stage.tsv:1: a stage and the day it began (YYYY-MM-DD) are needed")
        self.stage("# nothing\n")
        self.assert_red("tools/checks/stage.tsv: one to four stages are needed, not 0")


class CornersTest(TreeTest):
    def corners(self, text):
        return self.write("tools/checks/corners.tsv", text)

    def test_a_folder_without_a_number_is_red(self):
        self.write("lib/fmt/beta/README.md", "")
        self.assert_red("tools/checks/corners.tsv: 'lib/fmt' has no number")

    def test_folders_that_are_not_ours_need_no_number(self):
        for name in ("buck-out/v2/a", "cache/x/a", ".git/objects/a", "tools/__pycache__/a", "gate/docs/a"):
            self.write(name, "")
        self.assert_green()

    def test_a_folder_that_is_gone_keeps_its_line(self):
        rows = "1\t.\there\n2\tlib/ds\there\n3\tsystems/shop\there\n4\ttools/checks\there\n5\tlib/old\t"
        self.corners(rows + "gone\n")
        self.assert_green()
        self.corners(rows + "here\n")
        self.assert_red("tools/checks/corners.tsv:5: 'lib/old' is not there")
        self.write("lib/old/README.md", "")
        self.corners(rows + "gone\n")
        self.assert_red("tools/checks/corners.tsv:5: 'lib/old' is there again")

    def test_a_corner_is_here_or_gone(self):
        self.corners(FILES["tools/checks/corners.tsv"] + "5\tlib/old\twent\n")
        self.assert_red("tools/checks/corners.tsv:6: number 5, a path, and 'here' or 'gone' are needed")

    def test_a_corner_has_a_path_of_two_parts(self):
        for path in ("lib", "", "lib/ds/checkrule", "lib/ds/", "/lib", "lib//ds", "lib/..", "./lib"):
            self.corners(FILES["tools/checks/corners.tsv"] + f"5\t{path}\tgone\n")
            self.assert_red(f"tools/checks/corners.tsv:6: '{path}' is no path of two parts")

    def test_numbers_have_no_gap(self):
        self.corners("1\t.\there\n2\tlib/ds\there\n4\tsystems/shop\there\n")
        self.assert_red("tools/checks/corners.tsv:3: number 3, a path, and 'here' or 'gone' are needed",
                        "tools/checks/corners.tsv: 'systems/shop' has no number", "tools/checks/corners.tsv: 'tools/checks' has no number")

    def test_number_1_is_the_whole_tree(self):
        wrong = "number 1 is '.', the whole tree, and no other number has this path"
        self.corners("1\tlib/ds\there\n2\tsystems/shop\there\n3\ttools/checks\there\n")
        self.assert_red(f"tools/checks/corners.tsv:1: {wrong}", "tools/checks/corners.tsv: '.' has no number",
                        "tools/checks/corners.tsv: 'lib/ds' has no number")
        self.corners(FILES["tools/checks/corners.tsv"] + "5\t.\there\n")
        self.assert_red(f"tools/checks/corners.tsv:6: {wrong}")

    def test_a_path_has_one_number(self):
        self.corners(FILES["tools/checks/corners.tsv"] + "5\tlib/ds\there\n")
        self.assert_red("tools/checks/corners.tsv:6: 'lib/ds' has a number already")

    def test_a_number_never_changes_its_path(self):
        before = self.root.parent / "before.tsv"
        before.write_text("1\t.\there\n2\tsystems/shop\there\n3\tlib/ds\there\n4\ttools/checks\there\n5\tlib/old\there\n", encoding="utf-8")
        code, lines = self.run_known("check", "--before", str(before))
        self.assertEqual((code, lines), (1, [f"tools/checks/corners.tsv: number {number} was '{path}' before"
                                             for number, path in ((2, "systems/shop"), (3, "lib/ds"), (5, "lib/old"))]))
        before.write_text("1\t.\there\n2\tlib/ds\there\n3\tsystems/shop\there\n", encoding="utf-8")
        self.assertEqual(self.run_known("check", "--before", str(before))[0], 0)

    def test_two_hundred_corners_are_enough(self):
        rows = FILES["tools/checks/corners.tsv"] + "".join(f"{number}\told/part{number}\tgone\n" for number in range(5, 201))
        self.corners(rows)
        self.assert_green()
        self.corners(rows + "201\told/part201\tgone\n")
        self.assert_red("tools/checks/corners.tsv: 201 corners, at most 200 are allowed")


class GoneTest(TreeTest):
    GOOD = "known.py: 4 lines, 3 tests, 2 checks of the gate: good"
    WRONG = "tools/checks/gone.tsv:1: a whole number above 0 and the day it was written (YYYY-MM-DD) are needed"
    NOTE = "tools/checks/gone.tsv:1: a note: this line is older than 14 days and counts no more, take it out"

    def gone(self, text):
        self.write("tools/checks/gone.tsv", text)

    def check_on(self, day):
        with unittest.mock.patch.object(known, "today", lambda: datetime.date.fromisoformat(day)):
            return self.run_known("check")

    def test_an_empty_file_is_green(self):
        for text in ("", "\n", "# nothing\n"):
            self.gone(text)
            self.assertEqual(self.check_on("2026-12-26"), (0, [self.GOOD]))

    def test_a_line_is_green(self):
        for number in ("300", "1", "999999999"):
            self.gone(f"{number}\t2026-12-26\n")
            self.assertEqual(self.check_on("2026-12-26"), (0, [self.GOOD]))

    def test_two_lines_are_red(self):
        for text in ("300\t2026-12-26\n20\t2026-12-27\n", "300\t2026-12-26\n0\tnope\n"):
            self.gone(text)
            self.assertEqual(self.check_on("2026-12-26"), (1, ["tools/checks/gone.tsv: at most one line is allowed, not 2"]))

    def test_a_number_of_0_is_red(self):
        for number in ("0", "-1", "+5", "05", "1.5", "x", "", " 5", "1000000000"):
            self.gone(f"{number}\t2026-12-26\n")
            self.assertEqual(self.check_on("2026-12-26"), (1, [self.WRONG]))

    def test_a_day_that_does_not_exist_is_red(self):
        for text in ("300\t2026-02-30\n", "300\t26.12.2026\n", "300\t20261226\n", "300\n", "300\t2026-12-26\tmore\n"):
            self.gone(text)
            self.assertEqual(self.check_on("2026-12-26"), (1, [self.WRONG]))

    def test_an_old_line_is_a_note_and_not_red(self):
        self.gone("300\t2026-12-26\n")
        self.assertEqual(self.check_on("2027-01-09"), (0, [self.GOOD]))
        self.assertEqual(self.check_on("2027-01-10"), (0, [self.NOTE, self.GOOD]))

    def test_a_day_ahead_is_green(self):
        self.gone("300\t2027-06-01\n")
        self.assertEqual(self.check_on("2026-12-26"), (0, [self.GOOD]))

    def test_without_the_file_there_is_no_answer(self):
        (self.root / "tools/checks/gone.tsv").unlink()
        with self.assertRaisesRegex(known.InputError, "gone.tsv: cannot be read"):
            self.run_known("check")


class ListTest(TreeTest):
    def git(self, *words, day="2026-12-26T00:00:00Z"):
        environment = dict(os.environ, **GIT, GIT_AUTHOR_DATE=day, GIT_COMMITTER_DATE=day)
        done = subprocess.run(["git", "-C", str(self.root), *words], check=True, capture_output=True, text=True, env=environment)
        return done.stdout.strip()

    def commit(self, text):
        self.git("add", "tools", "lib", "systems")
        self.git("commit", "-q", "-m", text)
        return self.git("rev-parse", "HEAD")[:16]

    def test_an_unknown_check_is_protected(self):
        path = self.write("rows.txt", "checkrows 1\ncheck\tcheck:fresh\tx\ncheck\tlib/ds/alpha:order_test\tx\ncheck\tcheck:fresh\ty\nquestion\tz\n")
        self.assertEqual(self.run_known("rows", str(path)), (0, ["f0fc9012441f8c31\tcheck:fresh\tunknown"]))

    def test_a_check_row_without_a_name_is_refused(self):
        path = self.write("rows.txt", "check\t\tx\n")
        with self.assertRaisesRegex(known.InputError, "rows.txt:1: a check without a name"):
            self.run_known("rows", str(path))

    def test_the_list_has_a_fixed_order_and_every_commit(self):
        self.git("init", "-q", "-b", "main")
        first = self.commit("first")
        removed = f"lib/ds/alpha:order_test\ttest\tnone\tremoved\t{PROOF}\tThe order."
        self.known(*LINES, removed)
        self.write("tools/checks/stage.tsv", "record\t2026-12-26\nrepair\t2027-01-25\n")
        second = self.commit("second")
        self.known(*LINES, removed, "check:clone\tgate\tmemory\ttrial\t-\tA copy.")
        wanted = [("stage", "repair", "2027-01-25", second), ("corner", "1", ".", "here"), ("corner", "2", "lib/ds", "here"),
                  ("corner", "3", "systems/shop", "here"), ("corner", "4", "tools/checks", "here"),
                  ("check", "ebc8a6b45eb15a0a", "lib/ds/alpha:alpha_fuzz", "none", "test", "always", "-", first, "-"),
                  ("check", "2176125d3541d32a", "check:evlock-lint", "old_logs", "house", "always", "-", first, "-"),
                  ("check", "44c54cce5a29d03b", "check:structure", "none", "gate", "always", "-", first, "-"),
                  ("check", "2a5dfacbae9edf72", "check:clone", "memory", "gate", "trial", "-", "-", "-"),
                  ("check", "293bca6e022138b2", "systems/shop/list:list_lock_test", "old_logs", "lock", "always", "-", first, "-"),
                  ("check", "f7f0a6de496ee1d0", "lib/ds/alpha:order_test", "none", "test", "removed", PROOF, second, "-")]
        self.assertEqual(self.run_known("list"), (0, ["\t".join(row) for row in wanted]))

    def test_the_list_takes_each_version_from_the_file(self):
        self.git("init", "-q", "-b", "main")
        self.known(*LINES, f"lib/ds/alpha:old_test\ttest\tnone\tremoved\t{PROOF}\tThe order.")
        self.commit("first")
        names = ("check:clone", "check:evlock-lint", "check:structure", "lib/ds/alpha:alpha_fuzz", "lib/ds/alpha:order_test",
                 "systems/shop/list:list_lock_test")
        versions = {name: f"{place:016x}" for place, name in enumerate(names, 1)}
        text = "".join(f"{name}\t{version}{'c' * 48}\n" for name, version in versions.items())
        path = str(self.write("versions.txt", text))
        fields = [row.split("\t") for row in self.run_known("list", "--versions", path)[1]]
        self.assertEqual({row[2]: row[8] for row in fields if row[0] == "check"}, {**versions, "lib/ds/alpha:old_test": "-"})
        for wrong, said in ((text.partition("\n")[2], "no version of 'check:clone'"), (text + text, "versions.txt:7: a name and the 64 digits"),
                            (text + "lib/ds/alpha:old_test\tcccc\n", "versions.txt:7: a name and the 64 digits")):
            self.write("versions.txt", wrong)
            with self.assertRaisesRegex(known.InputError, said):
                self.run_known("list", "--versions", path)

    def test_a_wrong_table_gives_no_list(self):
        self.git("init", "-q", "-b", "main")
        self.write("tools/checks/stage.tsv", "record\n")
        self.commit("first")
        with self.assertRaisesRegex(known.InputError, "stage.tsv:1: a stage and the day"):
            self.run_known("list")

    def test_a_line_that_came_by_a_merge_names_the_merge(self):
        self.git("init", "-q", "-b", "main")
        self.commit("first")
        self.git("checkout", "-q", "-b", "side")
        self.known(*LINES, "check:clone\tgate\tnone\talways\t-\tA copy.")
        self.commit("side")
        self.git("checkout", "-q", "main")
        self.git("merge", "-q", "--no-ff", "-m", "merge", "side")
        merge = self.git("rev-parse", "HEAD")[:16]
        fields = [row.split("\t") for row in self.run_known("list")[1]]
        self.assertEqual([row[7] for row in fields if row[2] == "check:clone"], [merge])

    def test_a_shallow_copy_has_no_list(self):
        self.git("init", "-q", "-b", "main")
        self.commit("first")
        self.write("tools/evlock.py", "x")
        self.commit("second")
        (self.root / ".git/shallow").write_text(self.git("rev-parse", "HEAD") + "\n", encoding="utf-8")
        with self.assertRaisesRegex(known.InputError, "no whole history"):
            self.run_known("list")

    def test_one_protected_line_is_enough(self):
        line = "systems/shop/list:list_lock_test\ttest\tnone\talways\t-\tNo word about a group."
        self.known("systems/shop/list:list_lock_test*\trandom\tnone\talways\t-\tA pattern with as many letters.", line, *LINES)
        lines = known.known_lines(self.root)[0]
        speaker, group = known.judged(lines, "systems/shop/list:list_lock_test")
        self.assertEqual((speaker.number, group), (3, "old_logs"))

    def test_the_number_is_the_one_of_the_answers(self):
        self.assertEqual(known.number_of("lib/ds/checkrule:rule_test"), "1b64c2597f61a408")
        self.assertEqual(known.number_of("check:structure"), "44c54cce5a29d03b")

    def test_a_target_pattern_covers_no_rule(self):
        lines = known.known_lines(self.root)[0]
        self.assertEqual(known.judged(lines, "check:fresh"), (None, "unknown"))
        self.assertEqual(known.judged(lines, "lib/ds/alpha:order_testx")[0].name, "*:*")
        self.assertFalse(known.Line(1, ["lib/d.:*", "test", "none", "always", "-", "x"]).covers("lib/ds:rule_test"))

    def test_the_line_is_printed_with_its_commit(self):
        self.git("init", "-q", "-b", "main")
        self.commit("first")
        self.write("tools/checks/gone.tsv", "# how many\tday\n300\t2026-12-26\n")
        second = self.commit("second")
        code, lines = self.run_known("list")
        rows = [line.split("\t") for line in lines]
        self.assertEqual(code, 0)
        self.assertEqual(len(rows), 12)
        self.assertEqual(rows[0][0], "stage")
        self.assertEqual([row[0] for row in rows[1:5]], ["corner"] * 4)
        self.assertEqual(rows[5], ["gone", "300", "2026-12-26", second])
        self.assertEqual([row[0] for row in rows[6:]], ["check"] * 6)

    def test_without_a_line_the_list_is_the_same(self):
        self.git("init", "-q", "-b", "main")
        self.commit("first")
        before = self.run_known("list")
        self.write("tools/checks/gone.tsv", "# how many\tday\n300\t2026-12-26\n")
        self.commit("second")
        self.write("tools/checks/gone.tsv", FILES["tools/checks/gone.tsv"])
        self.commit("third")
        after = self.run_known("list")
        rows = [line.split("\t") for line in after[1]]
        self.assertEqual(after, before)
        self.assertEqual([row[0] for row in rows[4:6]], ["corner", "check"])

    def test_a_line_not_committed_has_no_commit(self):
        self.git("init", "-q", "-b", "main")
        self.commit("first")
        self.write("tools/checks/gone.tsv", "# how many\tday\n300\t2026-12-26\n")
        rows = [line.split("\t") for line in self.run_known("list")[1]]
        self.assertEqual(rows[5], ["gone", "300", "2026-12-26", "-"])

    def test_a_wrong_line_gives_no_list(self):
        self.git("init", "-q", "-b", "main")
        self.write("tools/checks/gone.tsv", "0\t2026-12-26\n")
        self.commit("first")
        with self.assertRaisesRegex(known.InputError, "gone.tsv:1: a whole number above 0"):
            self.run_known("list")

    def test_an_old_line_is_still_printed(self):
        self.git("init", "-q", "-b", "main")
        self.commit("first")
        self.write("tools/checks/gone.tsv", "5\t2020-01-01\n")
        second = self.commit("second")
        code, lines = self.run_known("list")
        self.assertEqual(code, 0)
        self.assertIn(f"gone\t5\t2020-01-01\t{second}", lines)
        self.assertFalse(any("a note" in line for line in lines))


class InputTest(TreeTest):
    def test_what_cannot_be_read_is_no_answer(self):
        self.write("lib/ds/alpha/BUCK", "c_test(name = \n")
        with self.assertRaisesRegex(known.InputError, "lib/ds/alpha/BUCK:1: cannot be read"):
            self.run_known("check")
        self.write("lib/ds/alpha/BUCK", "c_test(name = NAME)\n")
        with self.assertRaisesRegex(known.InputError, "a test without a plain name"):
            self.run_known("check")

    def test_without_the_gate_there_is_no_answer(self):
        (self.root / "gate/gate/order.txt").unlink()
        with self.assertRaisesRegex(known.InputError, "order.txt: cannot be read"):
            self.run_known("check")


class ProgramTest(TreeTest):
    """The program as a caller starts it: without --root it takes the repository it stands in."""

    def start(self, *words, **environment):
        program = shutil.copy(HERE.parents[1] / "known.py", self.root / "tools/checks/known.py")
        done = subprocess.run([sys.executable, "-I", "-B", program, *words], capture_output=True, text=True, env=dict(os.environ, **environment))
        return done.returncode, done.stdout.splitlines(), done.stderr.splitlines()

    def test_the_program_says_good_and_wrong(self):
        self.assertEqual(self.start("check"), (0, ["known.py: 4 lines, 3 tests, 2 checks of the gate: good"], []))
        self.write("tools/checks/stage.tsv", "repair\t2026-12-26\n")
        self.assertEqual(self.start("check"), (1, ["tools/checks/stage.tsv:1: 'record' must stand here"], []))

    def test_no_answer_is_one_line_and_exit_2(self):
        for words in ((), ("check", "more"), ("rows",), ("rows", "not-there.txt"), ("list", "--versions", "not-there.txt"), ("list",)):
            code, out, error = self.start(*words)
            self.assertEqual((code, out, len(error), error[0][:10]), (2, [], 1, "known.py: "))

    def test_without_git_there_is_no_list(self):
        code, out, error = self.start("list", PATH=str(self.root))
        self.assertEqual((code, out, len(error)), (2, [], 1))


if __name__ == "__main__":
    unittest.main()
