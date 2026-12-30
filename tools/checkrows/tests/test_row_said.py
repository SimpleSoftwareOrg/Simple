import json
import os
import pathlib
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import rows_kit

from rows_kit import checkrows, row_said


class SaidTests(unittest.TestCase):
    def test_exit_code_zero_and_no_results_is_not_green(self):
        with tempfile.TemporaryDirectory() as folder:
            base = pathlib.Path(folder)
            empty = base / "empty"
            empty.write_text("")
            probe = base / "probe"
            probe.write_text('{"probe":"unavailable","errno":1}\n')
            missing = base / "missing"
            runs = base / "runs.tsv"
            lines = [
                f"test\tlib/ds/due:due_at_test\t{empty}\t-\t-\talways\n",
                f"test\tlib/ds/due:due_end_test\t{missing}\t-\t-\talways\n",
                f"test\tlib/ds/due:other_test\t{probe}\t-\t-\talways\n",
                "test\tlib/ds/due:no_path_test\tno\0path\t-\t-\talways\n",
            ]
            runs.write_text("".join(lines))
            root = base / "tree"
            rows_kit.tree(root)
            result = rows_kit.run_cli("--root", root, "block", runs, "--required", "4", *rows_kit.COMMON_OPTIONS)
            self.assertEqual(result.returncode, 0, result.stderr)
            check_lines = [line.split("\t") for line in result.stdout.splitlines() if line.startswith("check\t")]
            self.assertEqual(len(check_lines), 4)
            self.assertEqual([fields[8] for fields in check_lines], [row_said.FAILED] * 4)
            self.assertEqual(row_said.said_by_test("lib/ds/due:due_at_test", "").word, row_said.FAILED)

    def test_results_that_do_not_fit(self):
        cases = [
            rows_kit.PASS % "a" + rows_kit.PASS % "b" + '{"summary":{"total":3,"passed":2}}\n',
            rows_kit.PASS % "a" + rows_kit.FAIL % "b" + '{"summary":{"total":2,"passed":2}}\n',
            rows_kit.PASS % "a" + rows_kit.PASS % "b",
            rows_kit.PASS % "a" + rows_kit.PASS % "a" + '{"summary":{"total":2,"passed":2}}\n',
            '{"id":"due/a","status":"pass","asserts":0,"reason":""}\n{"summary":{"total":1,"passed":1}}\n',
            '{"id":"due/a","status":"skip","asserts":1,"reason":""}\n{"summary":{"total":1,"passed":0}}\n',
        ]
        for text in cases:
            self.assertEqual(row_said.said_by_test("lib/ds/due:due_at_test", text).word, row_said.FAILED, text)
        green = rows_kit.GREEN_RESULTS
        for length in range(len(green) - 1):
            self.assertEqual(row_said.said_by_test("lib/ds/due:due_at_test", green[:length]).word, row_said.FAILED, length)
        self.assertEqual(row_said.said_by_test("lib/ds/due:due_at_test", green[:-1]).word, row_said.GREEN)
        self.assertEqual(row_said.said_by_test("lib/ds/due:due_at_test", green).word, row_said.GREEN)

    def test_a_failed_case_in_results_that_do_not_fit_is_not_red(self):
        fail, summary = rows_kit.FAIL % "b", '{"summary":{"total":%d,"passed":%d}}\n'
        self.assertEqual(row_said.said_by_test("lib/ds/due:due_at_test", fail + summary % (1, 0)).word, row_said.RED)
        cases = [
            fail,
            fail + summary % (2, 0),
            fail + fail + summary % (2, 0),
            fail + "[]\n" + summary % (2, 0),
            fail + '{"id":"due/a","status":"skip","asserts":1,"reason":""}\n' + summary % (2, 0),
        ]
        for text in cases:
            self.assertEqual(row_said.said_by_test("lib/ds/due:due_at_test", text).word, row_said.FAILED, text)

    def test_a_house_or_gate_file_that_is_missing_or_empty(self):
        with tempfile.TemporaryDirectory() as folder:
            base = pathlib.Path(folder)
            root, runs, empty = base / "tree", base / "runs.tsv", base / "empty"
            rows_kit.tree(root)
            empty.write_text("")
            for path in (base / "missing", empty):
                runs.write_text(f"house\t-\t{path}\t-\t-\talways\n")
                house = rows_kit.run_cli("--root", root, "block", runs, "--required", "7", *rows_kit.COMMON_OPTIONS)
                words = [line.split("\t")[8] for line in house.stdout.splitlines() if line.startswith("check\t")]
                self.assertEqual((house.returncode, words), (0, [row_said.FAILED] * 7), house.stderr)

                runs.write_text(f"gate\tlib/ds/due\t{path}\t-\t-\talways\n")
                gate = rows_kit.run_cli("--root", root, "block", runs, "--required", "0", *rows_kit.COMMON_OPTIONS)
                self.assertEqual(gate.returncode, 1, gate.stderr)
                self.assertNotIn("check\t", gate.stdout)
                self.assertEqual(len(gate.stderr.splitlines()), 1, gate.stderr)

    def test_a_verdict(self):
        target = "lib/ds/due:due_fuzz"
        self.assertEqual(row_said.said_by_random(target, "pass\n").word, row_said.GREEN)
        failed = row_said.said_by_random(target, "fail rc=77\n")
        self.assertEqual(failed.word, row_said.RED)
        self.assertEqual(failed.findings.total(), 1)
        expected_key = row_said.finding_key("random", target, "", "rc=77")
        self.assertEqual(list(failed.findings.keys()), [expected_key])
        for bad in ("pass\npass\n", "", "fail no verdict\n", "pass"):
            self.assertEqual(row_said.said_by_random(target, bad).word, row_said.FAILED, bad)

    def test_the_house_rules(self):
        good = row_said.said_by_house(rows_kit.HOUSE_GOOD)
        self.assertEqual(len(good), 7)
        for name in ("check:evlock-lint", "check:evlock-check", "check:evlock-grows", "check:evborders", "check:evlimits", "check:tagtypedefs"):
            self.assertEqual(good[name].word, row_said.GREEN, name)
        self.assertEqual(good["check:debtcheck"].word, row_said.NOTHING)

        red = row_said.said_by_house(rows_kit.HOUSE_RED)
        self.assertEqual(red["check:evborders"].word, row_said.RED)
        self.assertEqual(red["check:evborders"].findings.total(), 2)
        self.assertEqual(len(red["check:evborders"].findings), 1)
        self.assertEqual(red["check:debtcheck"].word, row_said.RED)
        self.assertEqual(red["check:debtcheck"].findings.total(), 1)
        self.assertTrue(checkrows.findings_key(red["check:debtcheck"].findings).startswith("9f2a0f27"))
        self.assertEqual(red["check:tagtypedefs"].word, row_said.RED)
        self.assertEqual(red["check:tagtypedefs"].findings.total(), 1)
        for name in ("check:evlock-lint", "check:evlock-check", "check:evlock-grows", "check:evlimits"):
            self.assertEqual(red[name].word, row_said.GREEN, name)

    def test_a_house_output_that_contradicts_itself(self):
        without_last = "\n".join(rows_kit.HOUSE_RED.splitlines()[:-1]) + "\n"
        self.assertEqual([item.word for item in row_said.said_by_house(without_last).values()], [row_said.FAILED] * 7)

        exit_two = rows_kit.HOUSE_RED.replace("evborders.py --root /made/up' exited 1", "evborders.py --root /made/up' exited 2")
        said = row_said.said_by_house(exit_two)
        self.assertEqual(said["check:evborders"].word, row_said.FAILED)
        self.assertEqual(said["check:debtcheck"].word, row_said.RED)
        self.assertEqual(said["check:tagtypedefs"].word, row_said.RED)

        missing_finding = rows_kit.HOUSE_RED.replace("raw-call lib/ds/due/src/due.c:4: read() is called\n", "")
        said = row_said.said_by_house(missing_finding)
        self.assertEqual(said["check:evborders"].word, row_said.FAILED)
        self.assertEqual(said["check:debtcheck"].word, row_said.RED)
        self.assertEqual(said["check:evlimits"].word, row_said.GREEN)

        wrong_count = rows_kit.HOUSE_GOOD.replace("allow entries in use; 0 findings", "allow entries in use; 1 findings")
        said = row_said.said_by_house(wrong_count)
        self.assertEqual(said["check:evlimits"].word, row_said.FAILED)
        for name in ("check:evlock-lint", "check:evlock-check", "check:evlock-grows", "check:evborders", "check:tagtypedefs"):
            self.assertEqual(said[name].word, row_said.GREEN, name)
        self.assertEqual(said["check:debtcheck"].word, row_said.NOTHING)

    def test_the_lines_of_the_gate(self):
        parsed = row_said.said_by_gate(rows_kit.GATE_LINES)
        self.assertEqual(parsed["check:structure"].said.word, row_said.RED)
        self.assertEqual(parsed["check:structure"].said.findings.total(), 1)
        self.assertEqual(parsed["check:structure"].cpu_ms, "390")
        self.assertEqual(parsed["check:structure"].wait_ms, "412")
        self.assertEqual(parsed["check:clone"].said.word, row_said.NOTHING)

        did_not_run = json.dumps({"check": "structure", "version": "ab" * 32, "said": "did_not_run", "ms": 0, "cpu_ms": 0, "findings": []}) + "\n"
        self.assertEqual(row_said.said_by_gate(did_not_run)["check:structure"].said.word, row_said.FAILED)

        bad_green = json.dumps({
            "check": "structure",
            "version": "ab" * 32,
            "said": "green",
            "ms": 5,
            "cpu_ms": 4,
            "findings": [{"key": rows_kit.KEY}],
        }) + "\n"
        self.assertEqual(row_said.said_by_gate(bad_green)["check:structure"].said.word, row_said.FAILED)

        cut = rows_kit.GATE_LINES[:-10]
        with self.assertRaises(row_said.Unreadable):
            row_said.said_by_gate(cut)
        with tempfile.TemporaryDirectory() as folder:
            base = pathlib.Path(folder)
            root = base / "tree"
            rows_kit.tree(root)
            gate_file = base / "gate.jsonl"
            gate_file.write_text(cut)
            runs = base / "runs.tsv"
            runs.write_text(f"gate\tlib/ds/due\t{gate_file}\t-\t-\talways\n")
            result = rows_kit.run_cli("--root", root, "block", runs, "--required", "1", *rows_kit.COMMON_OPTIONS)
            self.assertEqual(result.returncode, 1)
            self.assertEqual([line for line in result.stdout.splitlines() if line.startswith("check\t")], [])
            self.assertIn("cannot be read", result.stderr)


if __name__ == "__main__":
    unittest.main()
