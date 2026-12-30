"""Tests for tools/cicover/cicover.py: small invented repositories, and the workflow files of this one."""

import contextlib
import hashlib
import importlib.util
import io
import os
import pathlib
import re
import tempfile
import unittest

HERE = pathlib.Path(__file__).resolve()
TREE = HERE.parents[3]
WORKFLOW = ".github/workflows/ci.yml"
SPEC = importlib.util.spec_from_file_location("cicover", HERE.parents[1] / "cicover.py")
cicover = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(cicover)


def digest(command):
    return hashlib.sha256(command.encode("utf-8")).hexdigest()


SIMPLE_CI = """name: ci
on:
  pull_request:
    branches: [main, dev]
defaults:
  run:
    shell: bash --noprofile --norc -euo pipefail {0}
jobs:
  check:
    runs-on: ubuntu-24.04
    steps:
      - uses: actions/checkout@0000000000000000000000000000000000000000
        with:
          persist-credentials: false
      - name: Lint code
        run: echo lint
"""


class RepoTest(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.root = pathlib.Path(folder.name).resolve() / "repo"
        self.root.mkdir()
        (self.root / ".github" / "workflows").mkdir(parents=True)
        (self.root / "tools" / "cicover").mkdir(parents=True)

    def write(self, rel, text):
        path = self.root / rel
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(text, encoding="utf-8")
        return path

    def write_bytes(self, rel, data):
        path = self.root / rel
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(data)
        return path

    def cover(self, *rows):
        header = "# job\tstep\tdigest\tword\tsentence\n"
        self.write("tools/cicover/cover.tsv", header + "\n".join(rows) + ("\n" if rows else ""))

    def run_cli(self, *args):
        out, err = io.StringIO(), io.StringIO()
        with contextlib.redirect_stdout(out), contextlib.redirect_stderr(err):
            code = cicover.main(["--root", str(self.root), *args])
        return code, out.getvalue().splitlines(), err.getvalue().splitlines()


class CoverCheckTest(RepoTest):
    def test_a_new_step_without_a_line_fails(self):
        self.write(".github/workflows/ci.yml", SIMPLE_CI)
        self.cover()
        code, lines, err = self.run_cli()
        self.assertEqual(code, 1)
        self.assertEqual(err, [])
        self.assertEqual(len(lines), 1)
        self.assertTrue(lines[0].startswith("missing\t.github/workflows/ci.yml\tcheck\tLint code\t"))
        self.assertIn(digest("echo lint"), lines[0])

    def test_a_changed_command_fails(self):
        self.write(".github/workflows/ci.yml", SIMPLE_CI.replace("echo lint", "echo lint-strict"))
        self.cover(f"check\tLint code\t{digest('echo lint')}\tbuild\tRuns the linter target. (simple//lint)")
        code, lines, err = self.run_cli()
        self.assertEqual(code, 1)
        self.assertEqual(err, [])
        self.assertEqual(
            lines,
            [
                f"changed\t.github/workflows/ci.yml\tcheck\tLint code\ttools/cicover/cover.tsv:2\t"
                f"{digest('echo lint')}\t{digest('echo lint-strict')}"
            ],
        )

    def test_a_line_without_a_step_fails(self):
        self.write(".github/workflows/ci.yml", SIMPLE_CI)
        self.cover(
            f"check\tLint code\t{digest('echo lint')}\tbuild\tRuns the linter target. (simple//lint)",
            f"check\tOld check\t{digest('echo old')}\tdropped\tRemoved by team agreement.",
        )
        code, lines, err = self.run_cli()
        self.assertEqual(code, 1)
        self.assertEqual(err, [])
        self.assertEqual(lines, [f"extra\ttools/cicover/cover.tsv:3\tcheck\tOld check\t{digest('echo old')}"])

    def test_a_list_prints_file_job_step_and_digest(self):
        self.write(".github/workflows/ci.yml", SIMPLE_CI)
        code, lines, err = self.run_cli("--list")
        self.assertEqual(code, 0)
        self.assertEqual(err, [])
        self.assertEqual(lines, [f".github/workflows/ci.yml\tcheck\tLint code\t{digest('echo lint')}"])

    def test_a_command_step_without_name_gets_a_stable_step_label(self):
        workflow = """name: ci
on: push
jobs:
  run:
    runs-on: ubuntu-24.04
    steps:
      - uses: actions/checkout@0000000000000000000000000000000000000000
      - run: echo second
"""
        self.write(".github/workflows/ci.yml", workflow)
        self.cover(f"run\tstep-2\t{digest('echo second')}\trule\tLanding rule.")
        code, lines, err = self.run_cli()
        self.assertEqual((code, err), (0, []))
        self.assertEqual(lines, ["cicover: 1 steps covered, 0 missing, 0 changed, 0 extra"])

    def test_non_command_uses_steps_are_not_required_in_cover(self):
        workflow = """name: ci
on: push
jobs:
  fetch:
    runs-on: ubuntu-24.04
    steps:
      - name: Checkout
        uses: actions/checkout@0000000000000000000000000000000000000000
      - name: Upload
        uses: actions/upload-artifact@0000000000000000000000000000000000000000
"""
        self.write(".github/workflows/ci.yml", workflow)
        self.cover()
        code, lines, err = self.run_cli()
        self.assertEqual((code, err), (0, []))
        self.assertEqual(lines, ["cicover: 0 steps covered, 0 missing, 0 changed, 0 extra"])

    def test_a_table_prints_counts_per_word(self):
        workflow = """name: ci
on: push
jobs:
  all:
    runs-on: ubuntu-24.04
    steps:
      - name: One
        run: echo 1
      - name: Two
        run: echo 2
      - name: Three
        run: echo 3
      - name: Four
        run: echo 4
      - name: Five
        run: echo 5
      - name: Six
        run: echo 6
"""
        self.write(".github/workflows/ci.yml", workflow)
        self.cover(
            f"all\tOne\t{digest('echo 1')}\tbuild\tTarget one. (simple//lint)",
            f"all\tTwo\t{digest('echo 2')}\tbuild\tTarget two. (simple//lint)",
            f"all\tThree\t{digest('echo 3')}\tafter\tWatched by release owner.",
            f"all\tFour\t{digest('echo 4')}\trule\tChecked at landing.",
            f"all\tFive\t{digest('echo 5')}\tonly for the runners\tHosted machine guard.",
            f"all\tSix\t{digest('echo 6')}\tdropped\tNo longer used, agreed by lead.",
        )
        code, lines, err = self.run_cli("--table")
        self.assertEqual((code, err), (0, []))
        self.assertEqual(
            lines,
            [
                "build\t2",
                "after\t1",
                "rule\t1",
                "only for the runners\t1",
                "dropped\t1",
                "total\t6",
            ],
        )

    def test_a_table_fails_when_coverage_fails(self):
        self.write(".github/workflows/ci.yml", SIMPLE_CI)
        self.cover()
        code, lines, err = self.run_cli("--table")
        self.assertEqual((code, err), (1, []))
        self.assertTrue(lines[0].startswith("missing\t"))

    def test_a_bad_word_or_column_count_or_empty_sentence_fails(self):
        self.write(".github/workflows/ci.yml", SIMPLE_CI)
        self.cover(
            f"check\tLint code\t{digest('echo lint')}\tunknown\tReason.",
            f"check\tLint code\t{digest('echo lint')}\tbuild\t   ",
            "check\tOnly four\tcols\tbuild",
        )
        code, lines, _ = self.run_cli()
        self.assertEqual(code, 1)
        self.assertTrue(any(line.startswith("bad-line\ttools/cicover/cover.tsv:2\t") for line in lines))
        self.assertTrue(any(line.startswith("bad-line\ttools/cicover/cover.tsv:3\t") for line in lines))
        self.assertTrue(any(line.startswith("bad-line\ttools/cicover/cover.tsv:4\t") for line in lines))

    def test_a_duplicate_line_or_duplicate_step_key_fails(self):
        self.write(".github/workflows/ci.yml", SIMPLE_CI)
        self.cover(
            f"check\tLint code\t{digest('echo lint')}\tbuild\tFirst. (simple//lint)",
            f"check\tLint code\t{digest('echo lint')}\tbuild\tSecond. (simple//lint)",
        )
        code, lines, _ = self.run_cli()
        self.assertEqual(code, 1)
        self.assertEqual(lines, ["duplicate-line\ttools/cicover/cover.tsv:3\tcheck\tLint code"])

        dup_ci = """name: ci
on: push
jobs:
  check:
    runs-on: ubuntu-24.04
    steps:
      - name: Same
        run: echo one
      - name: Same
        run: echo two
"""
        self.write(".github/workflows/ci.yml", dup_ci)
        self.cover(f"check\tSame\t{digest('echo one')}\tbuild\tTarget. (simple//lint)")
        code, lines, _ = self.run_cli()
        self.assertEqual(code, 1)
        self.assertTrue(any(line.startswith("duplicate-step\t.github/workflows/ci.yml\tcheck\tSame") for line in lines))

    def test_a_bad_digest_format_fails(self):
        self.write(".github/workflows/ci.yml", SIMPLE_CI)
        self.cover(
            f"check\tLint code\t{digest('echo lint').upper()}\tbuild\tUpper hex. (simple//lint)",
            "check\tOther\tnotadigest\tbuild\tShort. (simple//lint)",
        )
        code, lines, _ = self.run_cli()
        self.assertEqual(code, 1)
        self.assertTrue(any(line.startswith("bad-line\ttools/cicover/cover.tsv:2\t") for line in lines))
        self.assertTrue(any(line.startswith("bad-line\ttools/cicover/cover.tsv:3\t") for line in lines))

    def test_a_control_char_or_edge_space_in_table_fails(self):
        self.write(".github/workflows/ci.yml", SIMPLE_CI)
        self.cover(
            f" check\tLint code\t{digest('echo lint')}\tbuild\tEdge space. (simple//lint)",
            f"check\tLint code\t{digest('echo lint')}\tbuild\tBad\x07char. (simple//lint)",
        )
        code, lines, _ = self.run_cli()
        self.assertEqual(code, 1)
        self.assertTrue(any(line.startswith("bad-line\ttools/cicover/cover.tsv:2\t") for line in lines))
        self.assertTrue(any(line.startswith("bad-line\ttools/cicover/cover.tsv:3\t") for line in lines))

    def test_a_multiline_command_digest_changes_on_any_line_edit(self):
        workflow_a = """name: ci
on: push
jobs:
  build:
    runs-on: ubuntu-24.04
    steps:
      - name: Multi
        run: |
          echo first
          echo second
"""
        workflow_b = workflow_a.replace("echo second", "echo second!")
        self.write(".github/workflows/ci.yml", workflow_a)
        expected = digest("echo first\necho second\n")
        self.cover(f"build\tMulti\t{expected}\tbuild\tMulti target. (simple//lint)")
        self.assertEqual(self.run_cli()[0], 0)

        self.write(".github/workflows/ci.yml", workflow_b)
        code, lines, _ = self.run_cli()
        self.assertEqual(code, 1)
        self.assertTrue(lines[0].startswith("changed\t"))

    def test_cover_option_takes_another_table_path(self):
        self.write(".github/workflows/ci.yml", SIMPLE_CI)
        alt = self.write("alt/cover.tsv", f"check\tLint code\t{digest('echo lint')}\trule\tAlt table.\n")
        code, lines, err = self.run_cli("--cover", str(alt))
        self.assertEqual((code, err), (0, []))
        self.assertEqual(lines, ["cicover: 1 steps covered, 0 missing, 0 changed, 0 extra"])

    def test_a_build_line_without_a_target_fails(self):
        self.write(WORKFLOW, SIMPLE_CI)
        self.cover(f"check\tLint code\t{digest('echo lint')}\tbuild\tRuns the linter.")
        code, lines, err = self.run_cli()
        self.assertEqual((code, err), (1, []))
        self.assertEqual(lines[0], "bad-line\ttools/cicover/cover.tsv:2\ta build line names its target (//)")


class ThisRepositoryTest(unittest.TestCase):
    def run_here(self, *args):
        out, err = io.StringIO(), io.StringIO()
        with contextlib.redirect_stdout(out), contextlib.redirect_stderr(err):
            code = cicover.main(["--root", str(TREE), *args])
        return code, out.getvalue().splitlines(), err.getvalue().splitlines()

    def test_each_workflow_file_is_read_and_no_run_line_is_lost(self):
        paths = [path for path in (TREE / ".github" / "workflows").iterdir() if path.suffix in (".yml", ".yaml")]
        names = {path.name for path in paths}
        self.assertTrue(paths)
        for path in paths:
            with self.subTest(path.name):
                wanted = re.findall(r"^      (?:- |  )run:", path.read_text(encoding="utf-8"), re.MULTILINE)
                self.assertEqual(len(cicover.read_workflow(path, names)), len(wanted))

    def test_the_table_of_this_repository_is_complete(self):
        code, lines, err = self.run_here()
        self.assertEqual((code, err, len(lines)), (0, [], 1), lines)
        self.assertRegex(lines[0], r"^cicover: [1-9][0-9]* steps covered, 0 missing, 0 changed, 0 extra$")

    def test_no_step_of_the_job_checks_waits_until_after_the_landing(self):
        rows, _ = cicover.read_cover(TREE / cicover.COVER_REL, cicover.COVER_REL)
        words = {row.word for row in rows.values() if row.job == "checks"}
        self.assertIn("rule", words)
        self.assertNotIn("after", words)


class ReusedAndMatrixTest(RepoTest):
    CALLER = "name: caller\non:\n  push:\njobs:\n  call-shared:\n    uses: {}\n    with:\n      mode: fast\n"
    SHARED = "name: shared\non:\n  workflow_call:\njobs:\n  verify:\n    steps:\n      - name: Shared check\n        run: echo shared\n"

    def test_steps_in_a_reused_workflow_are_found_once(self):
        self.write(".github/workflows/caller.yml", self.CALLER.format("./.github/workflows/shared.yaml"))
        self.write(".github/workflows/second.yml", self.CALLER.format("./.github/workflows/shared.yaml"))
        self.write(".github/workflows/shared.yaml", self.SHARED)
        code, lines, err = self.run_cli("--list")
        self.assertEqual((code, err), (0, []))
        self.assertEqual(lines, [f".github/workflows/shared.yaml\tverify\tShared check\t{digest('echo shared')}"])

    def test_a_reused_workflow_that_is_not_read_is_refused(self):
        self.write("outside.yml", self.SHARED)
        self.write(".github/workflows/notes.txt", self.SHARED)
        self.write(".github/workflows/deep/shared.yml", self.SHARED)
        (self.root.parent / "outside.yml").write_text(self.SHARED, encoding="utf-8")
        for target in ("./.github/workflows/missing.yml", "./outside.yml", "./../outside.yml", "./.github/workflows/../../outside.yml",
                       "./.github/workflows/notes.txt", "./.github/workflows/deep/shared.yml", ".github/workflows/ci.yml",
                       "org/repo/.github/workflows/check.yml@main"):
            with self.subTest(target):
                self.write(WORKFLOW, self.CALLER.format(target))
                code, lines, err = self.run_cli("--list")
                self.assertEqual((code, lines), (2, []))
                self.assertEqual(err, [f"cicover: {WORKFLOW}:6: reused workflow '{target}' is no file of .github/workflows"])

    def test_steps_in_a_matrix_job_are_found_once(self):
        self.write(WORKFLOW, """name: ci
on:
  push:
jobs:
  legs:
    strategy:
      fail-fast: false
      matrix: ${{ fromJSON(needs.plan.outputs.matrix) }}
    steps:
      - name: Leg ${{ matrix.shard }}
        run: echo "${{ matrix.shard }}"
""")
        code, lines, err = self.run_cli("--list")
        self.assertEqual((code, err), (0, []))
        command = 'echo "${{ matrix.shard }}"'
        self.assertEqual(lines, [f"{WORKFLOW}\tlegs\tLeg ${{{{ matrix.shard }}}}\t{digest(command)}"])


FORM = "name: ci\non:\n  push:\n    branches: [main]\njobs:\n  check:\n    runs-on: free\n    steps:\n      - name: One\n        run:{}\n"
AFTER = "      - name: Two\n        run: echo two\n"


class FormTest(RepoTest):
    def assert_command(self, value, command):
        self.write(WORKFLOW, FORM.format(value) + AFTER)
        code, lines, err = self.run_cli("--list")
        self.assertEqual((code, err), (0, []), value)
        self.assertEqual(lines, [f"{WORKFLOW}\tcheck\tOne\t{digest(command)}", f"{WORKFLOW}\tcheck\tTwo\t{digest('echo two')}"], value)

    def assert_refused(self, text, number, reason):
        self.write(WORKFLOW, text)
        code, lines, err = self.run_cli("--list")
        self.assertEqual((code, lines), (2, []), text)
        self.assertEqual(err, [f"cicover: {WORKFLOW}:{number}: {reason}"], text)

    def test_a_command_on_the_line_is_read_as_yaml_reads_it(self):
        for value, command in ((" echo a  # note", "echo a"), (" echo don't#b  ", "echo don't#b"), (' echo "a # b"', 'echo "a'),
                               (" ./x a:b ~ [c] {d}", "./x a:b ~ [c] {d}"), (" 'echo it''s: # b' # note", "echo it's: # b"),
                               (' "echo: # b"  ', "echo: # b"), (" 'true'", "true"), (" truely", "truely")):
            with self.subTest(value):
                self.assert_command(value, command)

    def test_a_command_in_a_block_is_read_as_yaml_reads_it(self):
        for sign, end in (("|", "\n"), ("|-", "")):
            body = "\n          echo 1\n            # b\n\n          \techo 2 \n\n        # note\n"
            with self.subTest(sign):
                self.assert_command(f" {sign}{body}", f"echo 1\n  # b\n\n\techo 2 {end}")
        for sign, end in ((">", "\n"), (">-", "")):
            with self.subTest(sign):
                self.assert_command(f" {sign}\n         echo 1\n         # b\n\n", f"echo 1 # b{end}")

    def test_document_marks_are_text_in_a_block(self):
        self.assert_command(" |\n          ---\n          ...\n", "---\n...\n")

    def test_one_document_mark_may_stand_first(self):
        self.write(WORKFLOW, "# note\n\n---\n" + SIMPLE_CI)
        self.assertEqual(self.run_cli("--list")[0], 0)

    def test_a_second_document_or_a_document_end_is_refused(self):
        reason = "a second document, or a document end"
        jobs = FORM.format(" echo 1").partition("\n")[2]
        self.assert_refused("name: one\n---\n" + jobs, 2, reason)
        self.assert_refused("---\n---\n" + FORM.format(" echo 1"), 2, reason)
        self.assert_refused("---\n" + FORM.format(" echo 1") + "---\n", 12, reason)
        self.assert_refused(FORM.format(" echo 1") + "--- # two\n", 11, reason)
        self.assert_refused(FORM.format(" echo 1") + "...\n", 11, reason)
        self.assert_refused("...\n" + FORM.format(" echo 1"), 1, reason)
        self.assert_refused(" ---\n" + FORM.format(" echo 1"), 1, "unexpected indentation, or a value that goes on over a second line")

    def test_a_run_that_is_no_known_form_is_refused(self):
        for value in ("{a: 1}", "[echo, hi]", "@x", "`x", "- x", "-x", "? x", ": x", ", x", "] x", "} x", "&a echo", "*a", "!!str echo",
                      "%x", "# note", " echo", "= x", "<<", "'echo", "'a' b", '"echo', '"a\\n"', "|+", "|2", ">+", "| # note"):
            with self.subTest(value):
                self.assert_refused(FORM.format(" " + value) + AFTER, 10, "a value of no known form")

    def test_a_run_that_yaml_reads_as_no_text_is_refused(self):
        for value in ("null", "~", "true", "False", "yes", "No", "on", "off", "y", "N", "1", "+1", "1.5", ".5", "0x1f", "0o17", "1_0", "1:30",
                      "2026-12-25", ".inf", "+.INF", ".nan"):
            with self.subTest(value):
                self.assert_refused(FORM.format(" " + value), 10, f"'{value}' is no text without quotes")

    def test_a_run_on_the_next_line_is_refused(self):
        for value in ("[echo, hi]", "|", "echo hi", "'echo hi'", "- echo", "*a", "{a: 1}"):
            with self.subTest(value):
                self.assert_refused(FORM.format(f"\n          {value}"), 11, "no 'key: value' line of a known form")
        self.assert_refused(FORM.format("\n          a: 1"), 10, "'run' must be a text")

    def test_an_empty_run_is_refused(self):
        self.assert_refused(FORM.format(""), 10, "empty value")
        for value in ("''", '""', "'  '"):
            self.assert_refused(FORM.format(" " + value), 10, "'run' must be a text")
        self.assert_refused(FORM.format(" |") + AFTER, 10, "a block without text")

    def test_a_run_that_goes_on_over_a_second_line_is_refused(self):
        reason = "unexpected indentation, or a value that goes on over a second line"
        self.assert_refused(FORM.format(" echo a\n          echo b"), 11, reason)
        self.assert_refused(FORM.format(" echo a\n\n          # note\n          echo b"), 13, reason)
        self.assert_refused(FORM.format(" |\n          echo a\n         echo b"), 12, reason)

    def test_a_colon_in_a_plain_run_is_refused(self):
        for value in ("echo a: b", "echo a:"):
            self.assert_refused(FORM.format(" " + value), 10, "a colon in a text without quotes")

    def test_a_block_that_yaml_reads_in_a_special_way_is_refused(self):
        self.assert_refused(FORM.format(" |\n\n          echo a"), 11, "a block that begins with an empty line")
        folded = "a folded block with an empty or an indented line"
        self.assert_refused(FORM.format(" >\n          echo a\n\n          echo b"), 10, folded)
        self.assert_refused(FORM.format(" >-\n          echo a\n            echo b"), 10, folded)
        self.assert_refused(FORM.format(" >-\n          echo a\n          \techo b"), 10, folded)

    def test_a_block_where_none_stands_today_is_refused(self):
        self.assert_refused(FORM.format(" echo 1").replace("name: One", "name: |\n          One"), 9, "a value of no known form")

    def test_a_flow_value_where_none_stands_today_is_refused(self):
        for old, new, number in (("on:\n  push:\n", "on: {push: {}, push: {}}\nenv:\n  push:\n", 2), ("on:\n", "env: {A: 1, A: 2}\non:\n", 2),
                                 ("[main]", "{a: 1}", 4), ("[main]", "[]", 4), ("[main]", "[main", 4), ("[main]", "[[main]]", 4),
                                 ("[main]", "[*a]", 4), ("on: free", "on: [free]", 7), ("on: free", "on: {group: free}", 7)):
            with self.subTest(new):
                self.assert_refused(FORM.format(" echo 1").replace(old, new, 1), number, "a value of no known form")

    def test_a_key_twice_is_refused_at_every_depth(self):
        text = FORM.format(" echo 1")
        self.assert_refused(text + "        run: echo 2\n", 11, "duplicate key 'run'")
        self.assert_refused(text.replace("- name: One", "- run: echo 2"), 10, "duplicate key 'run'")
        self.assert_refused(text + "    steps:\n      - run: echo 2\n", 11, "duplicate key 'steps'")
        self.assert_refused(text + "  check:\n    steps:\n      - run: echo 2\n", 11, "duplicate key 'check'")
        self.assert_refused(text + "jobs:\n  other:\n    steps:\n      - run: echo 2\n", 11, "duplicate key 'jobs'")
        self.assert_refused(text + "        env:\n          A: 1\n          A: 2\n", 13, "duplicate key 'A'")

    def test_an_unknown_key_is_refused_where_keys_are_known(self):
        text = FORM.format(" echo 1")
        self.assert_refused(text + "        shell: sh\n", 11, "unknown key 'shell'")
        self.assert_refused(text + "    container: image\n", 11, "unknown key 'container'")
        self.assert_refused(text + "Jobs:\n  other: x\n", 11, "unknown key 'Jobs'")

    def test_a_line_of_no_known_form_is_refused(self):
        for line in ("'run': echo 2", "run:echo 2", "run : echo 2", "? run", "<<: *a", "%YAML", "text", "- run: echo 2"):
            with self.subTest(line):
                self.assert_refused(FORM.format(" echo 1") + f"        {line}\n", 11, "no 'key: value' line of a known form")

    def test_a_list_of_no_known_form_is_refused(self):
        text = FORM.format(" echo 1")
        for line in ("-", "- echo", "- - run: echo 2", "-  run: echo 2", "- # note", "- {run: echo 2}", "-\trun: echo 2"):
            with self.subTest(line):
                reason = {"- echo": "no 'key: value' line of a known form", "-\trun: echo 2": "tab outside of a block"}.get(
                    line, "no '- key: value' line of a list")
                self.assert_refused(text + f"      {line}\n", 11, reason)
        self.assert_refused(text + "       - run: echo 2\n", 11, "no '- key: value' line of a list")
        self.assert_refused(text.replace("    steps:\n      -", "    steps:\n    -").replace("        run", "      run"), 8, "empty value")
        self.assert_refused(text.replace("runs-on: free", "runs-on:\n      - free"), 8, "no 'key: value' line of a known form")

    def test_an_anchor_at_a_key_is_refused(self):
        self.assert_refused(FORM.format(" echo 1").replace("  check:", "  check: &a"), 6, "a value of no known form")

    def test_a_file_with_unsafe_characters_is_refused(self):
        text = FORM.format(" |\n          echo a{}echo b")
        for mark in ("\r", "\r\n", "\0", "\x0b", "\x85", "\u2028", "\ufeff"):
            with self.subTest(repr(mark)):
                self.write_bytes(WORKFLOW, text.format(mark).encode("utf-8"))
                code, lines, err = self.run_cli("--list")
                self.assertEqual((code, lines), (2, []))
                self.assertEqual(err, [f"cicover: {WORKFLOW}:11: control character, carriage return or byte order mark"])

    def test_a_line_of_blanks_or_a_tab_is_refused(self):
        for blanks in (" ", "            ", "\t"):
            self.assert_refused(FORM.format(f" |\n          echo a\n{blanks}\n          echo b"), 12, "a line of blanks only")
        self.assert_refused(FORM.format(" echo a\t# note"), 10, "tab outside of a block")
        self.assert_refused(FORM.format(" echo a") + "\trun: echo b\n", 11, "tab outside of a block")

    def test_a_file_without_a_last_line_end_is_refused(self):
        self.assert_refused(FORM.format(" |\n          echo a")[:-1], 11, "the last line has no line end")

    def test_a_file_without_jobs_is_refused(self):
        for text in ("", "# note\n", "---\n", "name: ci\n", "name: ci\non:\n  push:\n"):
            self.assert_refused(text, 1, "no jobs")
        self.assert_refused("name: ci\njobs: none\n", 2, "no jobs")
        self.assert_refused("name: ci\njobs:\n", 2, "empty value")

    def test_a_job_without_steps_or_with_two_kinds_is_refused(self):
        text = FORM.format(" echo 1")
        self.assert_refused(text + "  other:\n    runs-on: free\n", 11, "needs either 'steps' or 'uses'")
        self.assert_refused(text + "  other: none\n", 11, "needs either 'steps' or 'uses'")
        self.assert_refused(text + "    uses: ./.github/workflows/ci.yml\n", 6, "needs either 'steps' or 'uses'")
        self.assert_refused(text + "  other:\n    steps: none\n", 12, "'steps' must be a list")

    def test_a_step_without_a_command_or_with_two_kinds_is_refused(self):
        text = FORM.format(" echo 1")
        self.assert_refused(text + "      - name: Two\n", 11, "needs either 'run' or 'uses'")
        self.assert_refused(text + f"        uses: org/action@{'0' * 40}\n", 9, "needs either 'run' or 'uses'")

    def test_a_step_name_that_is_no_text_is_refused(self):
        self.assert_refused(FORM.format(" echo 1").replace("One", "''"), 9, "'name' must be a text")
        self.assert_refused(FORM.format(" echo 1").replace("One", "null"), 9, "'null' is no text without quotes")

    def test_an_action_of_this_repository_or_without_a_commit_is_refused(self):
        for action in ("./.github/actions/lint", "docker://image", "org/action@v1", f"./org@{'0' * 40}x"):
            with self.subTest(action):
                self.assert_refused(FORM.format(" echo 1") + f"      - uses: {action}\n", 11,
                                    f"'{action}' is no action of another repository at a commit")


class FileTest(RepoTest):
    def assert_error(self, *lines):
        code, out, err = self.run_cli("--list")
        self.assertEqual((code, out), (2, []))
        self.assertEqual(err, list(lines))

    def test_a_workflow_file_that_cannot_be_read_is_an_error(self):
        path = self.root / WORKFLOW
        path.mkdir()
        self.assert_error(f"cicover: {WORKFLOW}: cannot be read (IsADirectoryError)")

    def test_a_missing_or_empty_workflow_folder_is_an_error(self):
        self.assert_error("cicover: .github/workflows: no workflow file")
        (self.root / ".github" / "workflows").rmdir()
        self.assert_error("cicover: .github/workflows: cannot be read (FileNotFoundError)")

    def test_a_missing_table_is_an_error(self):
        self.write(WORKFLOW, SIMPLE_CI)
        code, lines, err = self.run_cli()
        self.assertEqual((code, lines), (2, []))
        self.assertEqual(err, ["cicover: tools/cicover/cover.tsv: cannot be read (FileNotFoundError)"])

    def test_an_invalid_utf8_workflow_is_an_error(self):
        self.write_bytes(WORKFLOW, b"name: ci\n\xff\xfe\n")
        self.assert_error(f"cicover: {WORKFLOW}:2: invalid UTF-8")

    def test_a_symbolic_link_is_an_error(self):
        self.write("real.yml", SIMPLE_CI)
        (self.root / WORKFLOW).symlink_to(self.root / "real.yml")
        self.assert_error(f"cicover: {WORKFLOW}: symbolic link")

    def test_bad_cli_usage_is_exit_2(self):
        for args in (("--list", "--table"), ("--table", "--list"), ("--unknown",), ("extra",), ("--root",), ("--cover",)):
            code, lines, err = self.run_cli(*args)
            self.assertEqual((code, lines), (2, []), args)
            self.assertEqual(len(err), 1)


if __name__ == "__main__":
    unittest.main()
