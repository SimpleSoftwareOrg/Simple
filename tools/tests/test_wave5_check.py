"""Tests of tools/wave5-check.sh: eight checks, clean on the sample, non-zero on every failing fixture, and on this
repository exactly the findings of repository_findings.txt."""

import collections
import concurrent.futures
import os
import re
import shutil
import subprocess
import tempfile
import unittest

import test_evborders
import test_evlock
from fixturetree import REPOSITORY, TESTS, TOOLS, git, tree

SCRIPT = os.path.join(TOOLS, "wave5-check.sh")
KNOWN = os.path.join(TESTS, "repository_findings.txt")
COUNTER_ON = "systems/demo_tally/counts/counter/src/counter_on.c"
COUNTER_H = "systems/demo_tally/counts/counter/counter.h"
NO_GATE = {"RIGOR_GATE_DIR": "/nonexistent-gate"}
LIMITS_CASES = [
    ("comment", [("edit", COUNTER_ON, "    (void)head;", "    (void)head; // a comment")]),
    ("short-name", [("edit", COUNTER_ON, "    (void)head;", "    int ab = 0;\n    (void)ab;\n    (void)head;")]),
    ("file-without-limits-scope", [("write", "tools/thing/thing.c", "int thing_one(void);\n")]),
]
TAG_CASES = [
    ("untagged", [("edit", COUNTER_H, "typedef struct counter_totals {", "typedef struct {")]),
    ("untagged", [("edit", COUNTER_H, "typedef struct counter_state {", "typedef union {")]),
]
FAILING = (test_evlock.LINT_CASES + test_evlock.NAME_CASES + test_evlock.CHECK_CASES + test_evlock.GROWS_CASES +
           test_evborders.CASES + LIMITS_CASES + TAG_CASES + [("error", [edit]) for edit in test_evlock.LOCK_SYNTAX_EDITS] +
           [("error", edits) for edits in test_evlock.SOURCE_ERROR_EDITS + test_evlock.CHECK_ERROR_EDITS] +
           [("error", edits) for edits in test_evborders.INPUT_ERRORS + test_evlock.SCOPE_ERRORS])
NOTES = ("evlock ", "evborders: ", "evlimits: ", "wave5-check: ", "debtcheck: ", "tagtypedefs: ", "evshape", "application '")
LOCK_SUMMARIES = (r"evlock lint: .*, 0 findings", r"evlock check: .*, 0 findings", r"evlock grows: .*, 0 findings")


def run_script(directory, *arguments, environment=None):
    result = subprocess.run([SCRIPT] + list(arguments), cwd=directory, capture_output=True, text=True, check=False,
                            env=dict(os.environ, **(environment or {})))
    return result.returncode, result.stdout + result.stderr


def failing_run(edits):
    with tree(edits, committed=True) as built:
        return run_script(built.root, "base", environment=NO_GATE)


def without_line(finding):
    """`<finding> <where>: <detail>` with the line number dropped from <where>, so that an edit above a finding
    does not change it."""
    name, _, rest = finding.partition(" ")
    where, _, detail = rest.partition(": ")
    return f"{name} {re.sub(r':[0-9]+$', '', where)}: {detail}"


def findings_of(output):
    """Every line that is not a tool's summary or note: the findings, and anything else a tool printed."""
    return collections.Counter(without_line(line) for line in output.split("\n") if line and not line.startswith(NOTES))


def known_findings():
    with open(KNOWN, encoding="utf-8") as handle:
        return collections.Counter(line for line in handle.read().split("\n") if line)


class Wave5Check(unittest.TestCase):

    def test_the_sample_tree_passes_all_eight_checks(self):
        with tree(committed=True) as built:
            code, output = run_script(built.root, "base")
            self.assertEqual(code, 0, output)
            self.assertIn("wave5-check: 8 of 8 checks passed against base", output)
            self.assertIn("tagtypedefs: 38 files, 0 untagged, 0 refused", output)
            self.assertIn("0 of 0 allow entries in use; 0 findings", output)

    def test_every_failing_fixture_makes_the_script_exit_non_zero(self):
        with concurrent.futures.ThreadPoolExecutor(os.cpu_count()) as pool:
            results = list(pool.map(failing_run, [edits for _, edits in FAILING]))
        for position, ((finding, _), (code, output)) in enumerate(zip(FAILING, results, strict=True)):
            with self.subTest(case=position, finding=finding):
                self.assertNotEqual(code, 0, output)
                self.assertIn("checks failed against base", output)
                if finding != "error":
                    self.assertIn(f"{finding} ", output)

    def test_a_touched_package_without_the_debt_tool_fails_only_the_sixth_check(self):
        with tree([("edit", COUNTER_ON, "    (void)head;", "    (void)head;\n")], committed=True) as built:
            code, output = run_script(built.root, "base", environment=NO_GATE)
            self.assertEqual(code, 1, output)
            self.assertIn("1 of 8 checks failed against base", output)
            self.assertIn("no gate directory", output)

    def test_an_untagged_typedef_fails_only_the_seventh_check(self):
        with tree(committed=True, base=TAG_CASES[0][1]) as built:
            code, output = run_script(built.root, "base")
            self.assertEqual(code, 1, output)
            self.assertIn("1 of 8 checks failed against base", output)
            self.assertIn(f"untagged {COUNTER_H}:9: struct counter_totals", output)
            self.assertIn("tagtypedefs: 38 files, 1 untagged, 0 refused", output)

    def test_a_tracked_file_that_the_build_reads_by_itself_is_refused(self):
        for name in (
            ".buckconfig.local",
            ".buckconfig.d/more",
            "lib/.buckconfig",
            "lib/BUCK.v2",
            "lib/\u00e9/BUCK.v2",
            "lib/PACKAGE",
            "TARGETS",
            "lib/BUCK_TREE",
            ".buckconfig.d/BUCK.fixture",
            "tools/tests/fixtures/.buckconfig.d/BUCK.fixture",
            ".buckversion",
        ):
            with self.subTest(name=name), tree([("write", name, "[rigor]\n")], committed=True) as built:
                self.assertEqual(run_script(built.root, "base")[0], 0)
                git(built.root, "add", "-f", name)
                code, output = run_script(built.root, "base")
                self.assertEqual(code, 1, output)
                self.assertIn(f"put its lines into BUCK or .buckconfig: {name}", output)

    def test_a_name_that_is_not_text_is_refused_too(self):
        for name in (b".buckconfig.d/\xff", b"lib/\xff/BUCK.v2"):
            with self.subTest(name=name), tree(committed=True) as built:
                place = os.path.join(os.fsencode(built.root), name)
                os.makedirs(os.path.dirname(place), exist_ok=True)
                with open(place, "wb") as file:
                    file.write(b"[rigor]\n")
                git(built.root, "add", "-f", os.fsdecode(name))
                done = subprocess.run(["bash", SCRIPT, "base"], cwd=built.root, capture_output=True, env={**os.environ, "LC_ALL": "C.UTF-8"})
                self.assertEqual(done.returncode, 1, done.stderr)
                self.assertIn(b"put its lines into BUCK or .buckconfig: " + name, done.stderr)

    def test_a_tracked_file_that_git_reads_by_itself_is_refused(self):
        for name in (".gitattributes", "lib/.gitattributes", "lib/\u00e9/.gitattributes"):
            with self.subTest(name=name), tree([("write", name, "*.c text eol=crlf\n")], committed=True) as built:
                self.assertEqual(run_script(built.root, "base")[0], 0)
                git(built.root, "add", "-f", name)
                code, output = run_script(built.root, "base")
                self.assertEqual(code, 1, output)
                self.assertIn(f"git reads this file and writes other bytes into the tree; take it away: {name}", output)

    def test_a_tracked_link_is_refused(self):
        for name, target in (("lib/other.txt", "../tools/evborders.py"), ("lib/nowhere", "/nowhere"), ("lib/\u00e9", "."), ("link", "."), ("\nlink", "."), ("\n/link", "."), ("lib/a b", ".")):
            with self.subTest(name=name), tree(committed=True) as built:
                os.makedirs(os.path.dirname(os.path.join(built.root, name)), exist_ok=True)
                os.symlink(target, os.path.join(built.root, name))
                self.assertEqual(run_script(built.root, "base")[0], 0)
                git(built.root, "add", "-f", name)
                code, output = run_script(built.root, "base")
                self.assertEqual(code, 1, output)
                self.assertIn(f"a link shows one file under two names; put the file itself here: \"{name.replace(chr(10), ' ')}\"", output)

    def test_a_setting_that_hides_a_submodule_is_refused(self):
        plain = '[submodule "gate"]\n\tpath = gate\n\turl = https://example.invalid/gate\n'
        for text, want, said in ((plain, 0, "8 of 8"), (plain + "\tignore = all\n", 1, "take this setting away: submodule.gate.ignore"),
                                 (plain + "\tIgnore = none\n", 1, "take this setting away: submodule.gate.ignore"), (plain + "\tignore\n", 1, "take this setting away"),
                                 (plain + "[submodule", 2, "git cannot read .gitmodules")):
            with self.subTest(text=text), tree([("write", ".gitmodules", text)], committed=True) as built:
                code, output = run_script(built.root, "base")
                self.assertEqual(code, want, output)
                self.assertIn(said, output)

    def test_no_answer_of_a_tool_is_no_yes(self):
        """The first command that asks for these words prints what it has, then fails."""
        for tool, words, said in (("git", "ls-files -s", "git cannot list the links"), ("git", "ls-files -z", "git cannot list the files"),
                                  ("sed", "120000", "git cannot list the links"), ("grep", "BUCK_TREE", "the names of the files cannot be looked through"),
                                  ("grep", "gitattributes", "the names of the files cannot be looked through")):
            with self.subTest(tool=tool, words=words), tree(committed=True) as built, tempfile.TemporaryDirectory() as place:
                with open(os.path.join(place, tool), "w", encoding="utf-8") as file:
                    file.write(f'#!/bin/bash\n{shutil.which(tool)} "$@"\ncode=$?\ncase "$*" in *"{words}"*) exit 2 ;; esac\nexit "$code"\n')
                os.chmod(os.path.join(place, tool), 0o755)
                code, output = run_script(built.root, "base", environment={"PATH": f"{place}:{os.environ['PATH']}"})
                self.assertEqual(code, 2, output)
                self.assertIn(said, output)

    def test_many_names_are_looked_through_without_room_for_a_file(self):
        with tree(committed=True) as built:
            blob = subprocess.run(["git", "-C", built.root, "hash-object", "-w", "--stdin"], input="x", capture_output=True, text=True, check=True).stdout.strip()
            names = ["lib/.gitattributes"] + [f"lib/{number:04}{'x' * 100}" for number in range(2000)]
            subprocess.run(["git", "-C", built.root, "update-index", "--index-info"], input="".join(f"100644 {blob}\t{name}\n" for name in names), text=True, check=True)
            result = subprocess.run(["bash", "-c", 'ulimit -f 0; exec "$0" base', SCRIPT], cwd=built.root, capture_output=True, text=True, check=False)
            self.assertEqual(result.returncode, 1, result.stderr)
            self.assertIn("take it away: lib/.gitattributes", result.stderr)

    def test_the_two_files_of_the_root_and_test_data_pass(self):
        names = (".buckconfig", ".buckroot", "tools/tests/fixtures/demo/BUCK.fixture", "tools/desk/packages.txt", ".github/ci/local.buckconfig")
        with tree([("write", name, "\n") for name in names], committed=True) as built:
            git(built.root, "add", "-f", *names)
            self.assertEqual(run_script(built.root, "base")[0], 0)

    def test_the_ratchet_and_the_rest_are_the_eight(self):
        """What the job `checks-debt` and the job `checks` run is what the script runs without a second word, each check once."""
        edits = TAG_CASES[0][1] + [("edit", COUNTER_ON, "    (void)head;", "    int ab = 0;\n    (void)ab;\n    (void)head;")]
        called = re.compile(r"^wave5-check: '(.*)' exited", re.MULTILINE)
        with tree(edits, committed=True) as built:
            whole, debt, rest = (run_script(built.root, "base", *part, environment=NO_GATE) for part in ([], ["debt"], ["rest"]))
        self.assertEqual([whole[0], debt[0], rest[0]], [1, 1, 1], whole[1] + debt[1] + rest[1])
        self.assertIn("1 of 1 checks failed against base", debt[1])
        self.assertIn("2 of 7 checks failed against base", rest[1])
        self.assertIn("3 of 8 checks failed against base", whole[1])
        self.assertEqual(sorted(called.findall(whole[1])), sorted(called.findall(debt[1]) + called.findall(rest[1])))
        self.assertEqual(findings_of(whole[1]), findings_of(debt[1]) + findings_of(rest[1]))

    def test_a_missing_base_revision_is_a_usage_error(self):
        with tree(committed=True) as built:
            for words in ([], [""], ["base", ""], ["base", "all"], ["base", "deb"], ["base", "debt", "rest"], ["", "rest"]):
                self.assertEqual(run_script(built.root, *words)[0], 2, words)
            self.assertNotEqual(run_script(built.root, "no-such-revision")[0], 0)

    def test_this_repository_has_exactly_its_known_findings_and_no_error(self):
        """The merge check fails on this repository until the code of repository_findings.txt is fixed or allowed.
        This test does not hide that: the lock checks must pass, no tool may end in an error, the script exits 1
        exactly when the list is not empty, and the findings must equal the list in both directions. A new finding,
        a fixed one and any tool error all fail it; the list changes only with the change that explains it."""
        code, output = run_script(REPOSITORY, "HEAD")
        actual, known = findings_of(output), known_findings()
        self.assertEqual(code, 1 if known else 0, output)
        for summary in LOCK_SUMMARIES:
            self.assertRegex(output, summary)
        self.assertNotIn("error:", output)
        self.assertNotIn("Traceback", output)
        self.assertNotRegex(output, r"exited [^1]")
        self.assertIn("; 0 legacy packages under no legacy root not checked; ", output)
        message = ("the findings on this repository differ from tools/tests/repository_findings.txt.\nMissing: "
                   f"{sorted((known - actual).elements())}\nNew: {sorted((actual - known).elements())}\nThe whole "
                   "current list:\n" + "\n".join(sorted(actual.elements())))
        self.assertEqual(actual, known, message)


if __name__ == "__main__":
    unittest.main()
