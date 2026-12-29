"""Tests of tools/debtcheck.sh: the lists of old findings only shrink, a line that goes is judged, a new list needs a new pin of the gate."""

import os
import unittest

from test_debtcheck import BUCK, SOURCE, Repository, count, git, run_debtcheck, touched, write


class ListsOnlyShrink(unittest.TestCase):
    """The lists of old findings, tools/debt/*.tsv, against those of the base. A stand-in for the gate's tool reports what the test plants."""

    LINE = "1\t12\tfunction-length\t//lib/scratch:scratch\tlib/scratch/scratch.c\tscratch_total\t{}\n"
    OTHER = "2\t0\tplain-integer-type\t//lib/other:other\tlib/other/other.h\tother\t{}\n"
    TWICE = '1\t0\tduplicate-definition\t\t\tkit\t{"locations":["lib/other/other.c","lib/scratch/scratch.c"]}\n'

    def setUp(self):
        self.repository = Repository({"lib/scratch/BUCK": BUCK, "lib/scratch/scratch.c": SOURCE, "lib/other/BUCK": "", "README": "",
                                      "tools/debt/baseline.tsv": self.LINE + self.OTHER + self.TWICE})
        self.addCleanup(self.repository.close)
        self.root, self.scratch = self.repository.root, self.repository.scratch
        self.report("", 0)

    def report(self, text, code):
        write(self.scratch, "report", text)
        write(self.scratch, "gate/tools/debt.sh", f'cat "{self.scratch}/report"\nexit {code}\n')
        for program in ("gate/out/release/rigor", "clang"):
            write(self.scratch, program, "#!/bin/sh\n")
            os.chmod(os.path.join(self.scratch, program), 0o755)

    def pin(self, digit):
        git(self.root, "checkout", "-q", "-b", "change")
        git(self.root, "update-index", "--add", "--cacheinfo", f"160000,{digit * 40},gate")
        git(self.root, "commit", "-q", "-m", "pin")

    def check(self, **files):
        for name, text in files.items():
            write(self.root, f"tools/debt/{name}.tsv", text)
        environment = {"RIGOR_GATE_DIR": "gate", "RIGOR_CLANG": "clang", "RIGOR_SYSROOT": "."}
        return run_debtcheck(self.root, "base", environment={name: os.path.join(self.scratch, path) for name, path in environment.items()})

    def test_a_number_that_is_not_whole_is_no_result(self):
        for line in (self.LINE.replace("1\t12\t", "1\t1.2e+01\t"), self.LINE.replace("1\t12\t", "one\t12\t"),
                     "\n" + self.LINE.replace("1\t12\t", "1\t1.2e+01\t"), self.LINE + "\n"):
            code, output = self.check(baseline=line + self.OTHER + self.TWICE)
            self.assertEqual(code, 2, output)
            self.assertIn("no whole number", output)

    def test_a_large_value_reaches_the_tool_as_it_is_written(self):
        large = self.LINE.replace("1\t12\t", "1\t14695981039346656037\t")
        write(self.root, "tools/debt/baseline.tsv", large + self.OTHER + self.TWICE)
        git(self.root, "commit", "-q", "-am", "large")
        write(self.root, "lib/scratch/scratch.c", SOURCE + "\n")
        write(self.scratch, "gate/tools/debt.sh", f'while [ "$1" != --baseline ]; do shift; done\ncp "$2" "{self.scratch}/given"\n')
        self.assertEqual(self.check()[0], 0)
        with open(os.path.join(self.scratch, "given"), encoding="utf-8") as handle:
            self.assertIn(large, handle.read())

    def test_the_same_lists_judge_nothing(self):
        code, output = self.check(baseline=self.OTHER + self.TWICE + self.LINE)
        self.assertEqual((code, touched(output)), (0, []), output)

    def test_a_line_more_and_a_higher_number_fail(self):
        whole = self.LINE + self.OTHER + self.TWICE
        for more in (whole + self.LINE.replace("scratch_total", "scratch_new"), whole.replace("1\t12", "2\t12"), whole.replace("1\t12", "1\t13")):
            code, output = self.check(baseline=more)
            self.assertEqual(code, 1, output)
            self.assertIn("the lists only shrink", output)

    def test_the_packages_of_a_line_that_went_or_fell_are_judged(self):
        for text, packages in ((self.LINE + self.TWICE, ["lib/other"]), (self.OTHER + self.TWICE, ["lib/scratch"]),
                               (self.LINE + self.OTHER, ["lib/other", "lib/scratch"]),
                               (self.LINE + self.OTHER.replace("2\t0", "1\t0") + self.TWICE, ["lib/other"])):
            code, output = self.check(baseline=text)
            self.assertEqual((code, touched(output)), (0, packages), output)

    def test_a_line_that_went_while_its_finding_is_there_fails(self):
        self.report("function-length\t//lib/scratch:scratch\tlib/scratch/scratch.c:3\tscratch_total\t{} value=12\n" + count("function-length", 1) + "\n", 1)
        code, output = self.check(baseline=self.OTHER + self.TWICE)
        self.assertEqual(code, 1, output)
        self.assertIn("1 remaining", output)

    def test_a_line_that_went_gets_no_credit_from_the_base(self):
        finding = 'kept-stack-address\t//lib/scratch:scratch\tlib/scratch/scratch.c:3\tscratch_total\t{"callee":"keep","path":["scratch_total"]}\n'
        line = "1\t0\t" + finding.replace(":3\t", "\t")
        self.report(finding + count("kept-stack-address", 1) + "\n", 1)
        write(self.root, "lib/scratch/scratch.c", SOURCE + "\n")
        code, output = self.check()
        self.assertEqual(code, 0, output)
        self.assertIn("the same in the same packages of base", output)
        write(self.root, "tools/debt/baseline.tsv", self.LINE + self.OTHER + self.TWICE + line)
        git(self.root, "commit", "-q", "-am", "listed")
        code, output = self.check(baseline=self.LINE + self.OTHER + self.TWICE)
        self.assertEqual(code, 1, output)
        self.assertIn("\nremaining\tkept-stack-address\t", output)

    def test_a_new_list_needs_a_new_pin_of_the_gate(self):
        code, output = self.check(newer=self.LINE.replace("function-length", "kept"))
        self.assertEqual(code, 1, output)
        self.assertIn("only with a new pin of the gate", output)
        self.pin("1")
        code, output = self.check(newer=self.LINE.replace("function-length", "kept"))
        self.assertEqual(code, 0, output)
        self.assertNotIn("raised\t", output)

    def test_what_a_new_list_holds_with_more_is_printed(self):
        self.pin("1")
        code, output = self.check(baseline=self.OTHER + self.TWICE, newer=self.LINE.replace("1\t12", "1\t14"))
        self.assertEqual((code, touched(output)), (0, ["lib/scratch"]), output)
        self.assertRegex(output, r"raised\t1\t14\tfunction-length\t.*was 1 12")

    def test_every_list_covers_and_one_line_covers_every_target(self):
        self.pin("1")
        finding = "missing\t//lib/scratch:{0}\tlib/scratch/scratch.h:4\tscratch_total\t{{}}\n"
        self.report(finding.format("more") + finding.format("again") + count("missing", 2) + "\n", 1)
        write(self.root, "lib/scratch/scratch.c", SOURCE + "\n")
        code, output = self.check(newer="1\t0\tmissing\t//lib/scratch:scratch\tlib/scratch/scratch.h\tscratch_total\t{}\n")
        self.assertEqual(code, 0, output)
        self.assertIn("2 finding(s) beyond the baseline credited as old debt, 0 remaining", output)

    def test_a_declaration_without_a_definition_is_left_out_and_one_of_another_type_is_not(self):
        write(self.root, "lib/scratch/scratch.c", SOURCE + "\n")
        for why, code in (("undefined", 0), ("type", 1)):
            finding = f'declaration-type-mismatch\t//lib/scratch:scratch\tlib/scratch/scratch.h:4\tscratch_total\t{{"why":"{why}"}}\n'
            self.report(finding + count("declaration-type-mismatch", 1) + "\n", 1)
            self.assertEqual(self.check()[0], code)

    def test_the_length_and_the_names_of_a_generated_file_are_left_out(self):
        finding = "file-length\t//lib/scratch:scratch\t{0}/scratch_text.c:501\t\t{{}} value=900\n"
        write(self.root, "lib/scratch/scratch.c", SOURCE + "\n")
        for folder, code in (("buck-out/v2/gen/simple/gen/lib/scratch", 0), ("lib/scratch", 1)):
            self.report(finding.format(folder) + count("file-length", 1) + "\n", 1)
            self.assertEqual(self.check()[0], code)


if __name__ == "__main__":
    unittest.main()
