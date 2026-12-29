"""Tests of tools/report_only.tsv in evlimits.py and debtcheck.sh: a rule of the list only reports in a package of the free half, and fails in the
held half, in a package the list does not name, with the trial off and without the list. Every other rule fails everywhere."""

import os
import shutil
import unittest
import unittest.mock

from fixturetree import REPOSITORY, TOOLS, run_main
import evlimits
import reportonly
import test_debtcheck
from test_debtcheck import HAVE_TOOLCHAIN, PLAIN_INT_HEADER, count, write
from test_evlimits import limits_tree

RULES = sorted(reportonly.MAY_ONLY_REPORT)
SHORT = "#include <stdint.h>\n\nstatic const int32_t ab = 1;\n"
LONG = "#include <stdint.h>\n\nstatic const int32_t " + "a" * 160 + " = 1;\n"
COMMENTED = "#include <stdint.h>\n\nstatic const int32_t sample_one = 1; // one\n"
FREE, HELD, UNNAMED = "lib/mod/freed", "lib/mod/holds", "lib/mod/other"


def list_text(state="on", rules=RULES, free=(FREE,), held=(HELD,)):
    rows = [("trial", state)] + [("rule", rule) for rule in rules] + [("free", name) for name in free] + [("held", name) for name in held]
    return "# a list\n" + "".join(f"{word}\t{value}\n" for word, value in rows)


def limits_of(text, source, package, *words):
    listed = [("write", reportonly.LIST, text)] if text is not None else []
    with limits_tree([*listed, ("write", f"{package}/BUCK", ""), ("write", f"{package}/src/sample.c", source)]) as built:
        return run_main(evlimits.main, ["--root", built.root, *words, "base"])


class Limits(unittest.TestCase):
    def test_a_rule_of_the_list_reports_in_the_free_half_and_fails_elsewhere(self):
        for rule, source in (("short-name", SHORT), ("line-length", LONG)):
            with self.subTest(rule=rule):
                code, output = limits_of(list_text(), source, FREE)
                self.assertEqual(code, 0, output)
                self.assertIn("evlimits: 1 findings only report, leave them", output)
                self.assertIn("; 0 findings", output)
                self.assertNotIn(f"{rule} ", output)
                for package in (HELD, UNNAMED):
                    code, output = limits_of(list_text(), source, package)
                    self.assertEqual(code, 1, output)
                    self.assertIn(f"{rule} {package}/src/sample.c:3: ", output)

    def test_the_word_reported_prints_them_with_rule_and_place(self):
        code, output = limits_of(list_text(), SHORT, FREE, "--reported")
        self.assertEqual(code, 0, output)
        self.assertIn(f"reported\tshort-name\t{FREE}/src/sample.c:3\tvariable 'ab'", output)

    def test_every_other_rule_fails_in_both_halves(self):
        for package in (FREE, HELD):
            code, output = limits_of(list_text(), COMMENTED, package)
            self.assertEqual(code, 1, output)
            self.assertIn(f"comment {package}/src/sample.c:3: ", output)

    def test_a_rule_that_the_list_does_not_name_fails(self):
        self.assertEqual(limits_of(list_text(rules=["line-length"]), SHORT, FREE)[0], 1)

    def test_one_word_or_no_list_makes_every_rule_fail_again(self):
        for text in (list_text(state="off"), None):
            self.assertEqual(limits_of(text, SHORT, FREE)[0], 1)

    def test_a_package_inside_a_free_one_is_a_package_of_its_own(self):
        listed = ("write", reportonly.LIST, list_text())
        inner = [("write", f"{FREE}/BUCK", ""), ("write", f"{FREE}/inner/BUCK", ""), ("write", f"{FREE}/inner/src/sample.c", SHORT)]
        with limits_tree([listed, *inner]) as built:
            self.assertEqual(run_main(evlimits.main, ["--root", built.root, "base"])[0], 1)

    def test_a_list_that_cannot_be_understood_is_no_result(self):
        for text in (list_text(rules=["function-length"]), list_text(state="maybe"), "rule\tshort-name\n", list_text(held=(FREE,)),
                     list_text() + "trial\ton\n", list_text() + "loose lib/mod/more\n"):
            with self.subTest(text=text):
                code, output = limits_of(text, SHORT, FREE)
                self.assertEqual(code, 2, output)
                self.assertIn(reportonly.LIST, output)


def finding(rule):
    return f'{rule}\t//lib/scratch:scratch\tlib/scratch/scratch.h:9\tscratch_state\t{{"where":"member"}}'


class Debt(test_debtcheck.StandIn):
    def judged(self, rule, text):
        if text is not None:
            write(self.repository.root, reportonly.LIST, text)
        return self.check(1, finding(rule), count(rule, 1))

    def test_a_rule_of_the_list_reports_in_the_free_half(self):
        for rule in RULES:
            with self.subTest(rule=rule):
                code, output = self.judged(rule, list_text(free=("lib/scratch",)))
                self.assertEqual(code, 0, output)
                self.assertIn(f"credited\t{finding(rule)}\treported only\n", output)
                self.assertIn("debtcheck: 1 finding(s) only report, leave them", output)

    def test_it_fails_in_the_held_half_in_no_half_with_the_trial_off_and_without_a_list(self):
        texts = (list_text(held=("lib/scratch",)), list_text(), list_text(state="off", free=("lib/scratch",)),
                 list_text(rules=[], free=("lib/scratch",)))
        for rule in RULES:
            self.assertEqual(self.judged(rule, None)[0], 1)
            for text in texts:
                code, output = self.judged(rule, text)
                self.assertEqual(code, 1, output)
                self.assertIn(f"remaining\t{finding(rule)}\n", output)
            os.remove(os.path.join(self.repository.root, reportonly.LIST))

    def test_every_other_rule_fails_in_the_free_half(self):
        for rule in ("function-length", "unchecked-narrowing-cast", "identifier-collision", "recursion"):
            code, output = self.judged(rule, list_text(free=("lib/scratch",)))
            self.assertEqual(code, 1, output)

    def test_a_list_that_frees_another_rule_is_no_result(self):
        code, output = self.judged("function-length", list_text(rules=["function-length"], free=("lib/scratch",)))
        self.assertEqual(code, 2, output)
        self.assertIn("tools/report_only.tsv cannot be read: rule\tfunction-length", output)

    def test_the_small_awk_of_the_runners_reads_the_list_too(self):
        small = shutil.which("mawk") or self.skipTest("no mawk here")
        os.makedirs(os.path.join(self.scratch, "small"))
        os.symlink(small, os.path.join(self.scratch, "small", "awk"))
        with unittest.mock.patch.dict(os.environ, PATH=os.path.join(self.scratch, "small") + ":" + os.environ["PATH"]):
            self.assertEqual(self.judged("line-length", list_text(free=("lib/scratch",)))[0], 0)
            self.assertEqual(self.judged("line-length", list_text(held=("lib/scratch",)))[0], 1)


@unittest.skipUnless(HAVE_TOOLCHAIN, "the gate's debt tool and the pinned toolchain are not at the configured paths")
class WithTheGate(unittest.TestCase):
    setUp, check = test_debtcheck.Ratchet.setUp, test_debtcheck.Ratchet.check

    def test_a_plain_int_of_the_gate_itself(self):
        write(self.root, "lib/scratch/scratch.h", PLAIN_INT_HEADER)
        for text, wanted in ((list_text(free=("lib/scratch",)), 0), (list_text(held=("lib/scratch",)), 1)):
            write(self.root, reportonly.LIST, text)
            code, output = self.check()
            self.assertEqual(code, wanted, output)
            self.assertRegex(output, r"plain-integer-type\t.*small_count")


class TheListItself(unittest.TestCase):
    def test_it_can_be_read_and_names_both_halves_of_real_packages(self):
        listed = reportonly.ReportOnly(REPOSITORY)
        self.assertEqual({"free", "held"}, set(listed.halves.values()))
        sides = list(listed.halves.values())
        self.assertLess(abs(sides.count("free") - sides.count("held")), 0.05 * len(sides))

    def test_the_two_readers_allow_the_same_rules(self):
        with open(os.path.join(TOOLS, "debtcheck.sh"), encoding="utf-8") as handle:
            allowed = handle.read().split('part[1] == "rule" && part[2] ~ /^(', 1)[1].split(")$/", 1)[0]
        self.assertEqual(set(allowed.split("|")), reportonly.MAY_ONLY_REPORT)


if __name__ == "__main__":
    unittest.main()
