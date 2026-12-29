"""Tests of tools/debtcheck.sh: the packages a change touches, the exit codes, and the ratchet itself on a scratch package in
a temporary git repository (never in the real tree). The ratchet tests need the gate's debt tool and pinned toolchain at the
paths of the environment (defaults: the lead's) and are skipped without them."""

import os
import re
import shutil
import subprocess
import tempfile
import unittest

from fixturetree import GIT_ENVIRONMENT, TOOLS

SCRIPT = os.path.join(TOOLS, "debtcheck.sh")
GATE = os.environ.get("RIGOR_GATE_DIR", "/data/simple-cache/gate-debt")
CLANG = os.environ.get("RIGOR_CLANG", "/data/simple-cache/gate-tc/llvm/bin/clang-19")
SYSROOT = os.environ.get("RIGOR_SYSROOT", "/data/simple-cache/gate-tc/sysroot")
HAVE_TOOLCHAIN = os.path.isfile(os.path.join(GATE, "tools", "debt.sh")) and os.path.isfile(CLANG) and os.path.isdir(SYSROOT)
NO_TOOLCHAIN = {"RIGOR_GATE_DIR": "/nonexistent-gate", "RIGOR_CLANG": "/nonexistent-clang",
                "RIGOR_SYSROOT": "/nonexistent-sysroot", "DEBTCHECK_BASELINE": "/nonexistent-baseline.tsv"}
BUCK = 'load("@gate//rules:c.bzl", "c_library")\n\nc_library(\n    name = "scratch",\n    srcs = ["scratch.c"],\n' \
       '    headers = ["scratch.h"],\n    deps = [],\n    visibility = ["PUBLIC"],\n)\n'
HEADER = ("#ifndef LIB_SCRATCH_SCRATCH_H\n#define LIB_SCRATCH_SCRATCH_H\n\n#include <stdint.h>\n\nstruct scratch_state {\n    uint32_t total;\n};"
          "\n\nuint32_t scratch_total(const struct scratch_state *state) __attribute__((warn_unused_result));\n\n#endif\n")
SOURCE = '#include "lib/scratch/scratch.h"\n\nuint32_t scratch_total(const struct scratch_state *state)\n{\n    return state->total;\n}\n'
PLAIN_INT_HEADER = HEADER.replace("    uint32_t total;\n", "    uint32_t total;\n    int small_count;\n")
TWICE_PLAIN_INT_HEADER = PLAIN_INT_HEADER.replace("};", "};\n\nstruct scratch_other {\n    int small_count;\n};", 1)
MORE_BUCK = BUCK + '\nc_library(\n    name = "more",\n    srcs = ["more.c"],\n    headers = ["more.h"],\n    deps = [":scratch"],\n' \
                   '    visibility = ["PUBLIC"],\n)\n'
MORE_HEADER = ('#ifndef LIB_SCRATCH_MORE_H\n#define LIB_SCRATCH_MORE_H\n\n#include "lib/scratch/scratch.h"\n\n'
               'uint32_t scratch_more(const struct scratch_state *state) __attribute__((warn_unused_result));\n\n#endif\n')
MORE_SOURCE = '#include "lib/scratch/more.h"\n\nuint32_t scratch_more(const struct scratch_state *state)\n{\n    return state->total + 1u;\n}\n'
TWIN_BUCK = BUCK + '\nc_library(\n    name = "twin",\n    srcs = ["{source}"],\n    headers = [],\n    deps = [],\n)\n'
TWIN_SOURCE = ('#include <stdint.h>\n\nuint32_t scratch_total(const void *state);\n\n'
               'uint32_t scratch_total(const void *state)\n{\n    return state != 0 ? 1u : 0u;\n}\n')


def git(root, *arguments):
    subprocess.run(["git", "-C", root] + list(arguments), check=True, capture_output=True, env=dict(os.environ, **GIT_ENVIRONMENT))


def write(root, relative, text):
    path = os.path.join(root, relative)
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "w", encoding="utf-8") as handle:
        handle.write(text)


def run_debtcheck(root, *arguments, environment=None):
    result = subprocess.run(["bash", SCRIPT] + list(arguments), cwd=root, capture_output=True, text=True, check=False,
                            env=dict(os.environ, **(environment or {})))
    return result.returncode, result.stdout + result.stderr


def touched(output):
    found = re.search(r"package\(s\) touched against \S+: (.*)", output)
    return found.group(1).split() if found else []


class Repository:
    def __init__(self, files):
        self.scratch = tempfile.mkdtemp(prefix="t702a-")
        self.root = os.path.join(self.scratch, "repo")
        os.makedirs(self.root)
        for relative, text in files.items():
            write(self.root, relative, text)
        git(self.root, "init", "-q", "-b", "base")
        git(self.root, "add", "-A")
        git(self.root, "commit", "-q", "-m", "base")

    def close(self):
        shutil.rmtree(self.scratch)


class Finder(unittest.TestCase):
    def setUp(self):
        files = {f"{top}/{name}/BUCK": "" for top, name in (("lib", "alpha"), ("lib", "beta"), ("apps", "gamma"),
                                                            ("systems", "delta"), ("lib", "alpha/inner"), ("tools", "other"))}
        files.update({f"{top}/{name}/{name.split('/')[-1]}.c": "int value;\n" for top, name in
                      (("lib", "alpha"), ("lib", "beta"), ("apps", "gamma"), ("systems", "delta"), ("lib", "alpha/inner"))})
        files.update({"README.md": "x\n", "lib/loose.c": "int loose;\n", "tools/other/tool.c": "int tool;\n", "docs/BUCK": ""})
        self.repository = Repository(files)
        self.addCleanup(self.repository.close)
        self.root = self.repository.root

    def packages(self):
        code, output = run_debtcheck(self.root, "base", environment=NO_TOOLCHAIN)
        return code, touched(output), output

    def test_an_untouched_tree_passes_at_once(self):
        code, output = run_debtcheck(self.root, "base", environment=NO_TOOLCHAIN)
        self.assertEqual(code, 0, output)
        self.assertIn("no package touched", output)

    def test_files_outside_packages_and_outside_the_three_roots_touch_nothing(self):
        for relative in ("README.md", "lib/loose.c", "tools/other/tool.c", "docs/new.md"):
            write(self.root, relative, "changed\n")
        code, found, output = self.packages()
        self.assertEqual((code, found), (0, []), output)

    def test_an_uncommitted_edit_and_an_untracked_file_touch_their_packages(self):
        write(self.root, "lib/beta/beta.c", "int changed;\n")
        write(self.root, "apps/gamma/new/file.c", "int added;\n")
        code, found, output = self.packages()
        self.assertEqual((code, found), (2, ["apps/gamma", "lib/beta"]), output)

    def test_a_committed_change_counts_and_a_later_base_hides_it(self):
        git(self.root, "checkout", "-q", "-b", "work")
        write(self.root, "systems/delta/delta.c", "int changed;\n")
        git(self.root, "commit", "-q", "-am", "change")
        self.assertEqual(self.packages()[1], ["systems/delta"])
        code, output = run_debtcheck(self.root, "HEAD", environment=NO_TOOLCHAIN)
        self.assertEqual((code, touched(output)), (0, []), output)

    def test_a_rename_touches_both_packages(self):
        git(self.root, "mv", "lib/beta/beta.c", "apps/gamma/beta.c")
        self.assertEqual(self.packages()[1], ["apps/gamma", "lib/beta"])

    def test_a_deleted_file_touches_its_package_and_a_deleted_package_touches_nothing(self):
        git(self.root, "rm", "-q", "lib/beta/beta.c")
        self.assertEqual(self.packages()[1], ["lib/beta"])
        shutil.rmtree(os.path.join(self.root, "systems/delta"))
        self.assertEqual(self.packages()[1], ["lib/beta"])

    def test_a_nested_package_is_judged_with_its_parent_and_alone_when_only_it_changed(self):
        write(self.root, "lib/alpha/inner/inner.c", "int changed;\n")
        self.assertEqual(self.packages()[1], ["lib/alpha/inner"])
        write(self.root, "lib/alpha/alpha.c", "int changed;\n")
        self.assertEqual(self.packages()[1], ["lib/alpha"])

    def test_a_changed_buck_file_touches_its_package(self):
        write(self.root, "lib/beta/BUCK", "# changed\n")
        self.assertEqual(self.packages()[1], ["lib/beta"])

    def test_usage_errors_exit_2(self):
        self.assertEqual(run_debtcheck(self.root)[0], 2)
        self.assertEqual(run_debtcheck(self.root, "no-such-revision")[0], 2)
        self.assertEqual(run_debtcheck(self.scratch_outside(), "base")[0], 2)

    def scratch_outside(self):
        return tempfile.gettempdir()


class MissingToolchain(unittest.TestCase):
    def setUp(self):
        self.repository = Repository({"lib/scratch/BUCK": BUCK, "lib/scratch/scratch.h": HEADER, "lib/scratch/scratch.c": SOURCE})
        self.addCleanup(self.repository.close)
        write(self.repository.root, "lib/scratch/scratch.c", SOURCE + "\n")

    def exit_with(self, **replacement):
        code, output = run_debtcheck(self.repository.root, "base", environment=dict(NO_TOOLCHAIN, **replacement))
        return code, output

    def test_each_missing_piece_exits_2_and_is_named(self):
        if not HAVE_TOOLCHAIN:
            self.skipTest("no toolchain to complete the other pieces")
        baseline = os.path.join(self.repository.scratch, "baseline.tsv")
        write(self.repository.scratch, "baseline.tsv", "")
        valid = {"RIGOR_GATE_DIR": GATE, "RIGOR_CLANG": CLANG, "RIGOR_SYSROOT": SYSROOT, "DEBTCHECK_BASELINE": baseline}
        for name, expected in (("RIGOR_GATE_DIR", "no gate directory"), ("RIGOR_CLANG", "no clang"),
                               ("RIGOR_SYSROOT", "no sysroot"), ("DEBTCHECK_BASELINE", "no baseline")):
            with self.subTest(missing=name):
                code, output = run_debtcheck(self.repository.root, "base", environment=dict(valid, **{name: NO_TOOLCHAIN[name]}))
                self.assertEqual(code, 2, output)
                self.assertIn(expected, output)

    def test_nothing_touched_passes_even_without_a_toolchain(self):
        git(self.repository.root, "checkout", "-q", "--", ".")
        self.assertEqual(self.exit_with()[0], 0)


@unittest.skipUnless(HAVE_TOOLCHAIN, "the gate's debt tool and the pinned toolchain are not at the configured paths")
class Ratchet(unittest.TestCase):
    def setUp(self):
        self.repository = Repository({"lib/scratch/BUCK": BUCK, "lib/scratch/scratch.h": HEADER, "lib/scratch/scratch.c": SOURCE})
        self.addCleanup(self.repository.close)
        self.root = self.repository.root
        self.baseline = os.path.join(self.repository.scratch, "baseline.tsv")
        environment = dict(os.environ, RIGOR_GATE_DIR=GATE, RIGOR_CLANG=CLANG, RIGOR_SYSROOT=SYSROOT)
        subprocess.run(["bash", os.path.join(GATE, "tools", "debt.sh"), "--cell", "simple", "--write-baseline", self.baseline,
                        "lib/scratch"], cwd=self.root, check=True, capture_output=True, env=environment)

    def check(self):
        return run_debtcheck(self.root, "base", environment={"DEBTCHECK_BASELINE": self.baseline})

    def write_baseline(self):
        subprocess.run(["bash", os.path.join(GATE, "tools", "debt.sh"), "--cell", "simple", "--write-baseline", self.baseline,
                        "lib/scratch"], cwd=self.root, check=False, capture_output=True,
                       env=dict(os.environ, RIGOR_GATE_DIR=GATE, RIGOR_CLANG=CLANG, RIGOR_SYSROOT=SYSROOT))

    def add_more(self, header):
        write(self.root, "lib/scratch/scratch.h", header)
        write(self.root, "lib/scratch/BUCK", MORE_BUCK)
        write(self.root, "lib/scratch/more.h", MORE_HEADER)
        write(self.root, "lib/scratch/more.c", MORE_SOURCE)

    def test_a_new_target_including_an_old_header_finding_passes(self):
        write(self.root, "lib/scratch/scratch.h", PLAIN_INT_HEADER)
        self.write_baseline()
        self.add_more(PLAIN_INT_HEADER)
        code, output = self.check()
        self.assertEqual(code, 0, output)
        self.assertRegex(output, r"credited\tplain-integer-type\t//lib/scratch:more\t.*small_count.*old debt of //lib/scratch:scratch")
        self.assertIn("1 finding(s) beyond the baseline credited", output)

    def test_a_new_finding_in_a_touched_header_still_fails(self):
        self.add_more(PLAIN_INT_HEADER)
        code, output = self.check()
        self.assertEqual(code, 1, output)
        self.assertIn("small_count", output)
        self.assertNotIn("credited\t", output)
        self.assertIn("0 finding(s) beyond the baseline credited as old debt, 2 remaining", output)

    def test_a_count_above_the_largest_baseline_count_fails(self):
        write(self.root, "lib/scratch/scratch.h", PLAIN_INT_HEADER)
        self.write_baseline()
        self.add_more(TWICE_PLAIN_INT_HEADER)
        code, output = self.check()
        self.assertEqual(code, 1, output)
        self.assertNotIn("credited\tplain-integer-type", output)
        self.assertRegex(output, r"plain-integer-type\t//lib/scratch:more\t.*small_count")

    def test_a_duplicate_definition_is_still_keyed_with_its_locations(self):
        write(self.root, "lib/scratch/BUCK", TWIN_BUCK.replace("{source}", "twin.c"))
        write(self.root, "lib/scratch/twin.c", TWIN_SOURCE)
        self.write_baseline()
        os.remove(os.path.join(self.root, "lib/scratch/twin.c"))
        write(self.root, "lib/scratch/BUCK", TWIN_BUCK.replace("{source}", "twin_moved.c"))
        write(self.root, "lib/scratch/twin_moved.c", TWIN_SOURCE)
        code, output = self.check()
        self.assertEqual(code, 1, output)
        self.assertRegex(output, r"duplicate-definition\t.*scratch_total.*twin_moved\.c")
        self.assertNotIn("credited\tduplicate-definition", output)

    def test_a_change_that_adds_nothing_passes(self):
        write(self.root, "lib/scratch/scratch.c", "\n" + SOURCE)
        code, output = self.check()
        self.assertEqual(code, 0, output)
        self.assertIn("1 package(s) touched", output)

    def test_a_plain_int_struct_member_fails_and_is_printed(self):
        write(self.root, "lib/scratch/scratch.h", PLAIN_INT_HEADER)
        code, output = self.check()
        self.assertEqual(code, 1, output)
        self.assertIn("plain-integer-type", output)
        self.assertIn("small_count", output)

    def test_a_source_that_does_not_scan_exits_2(self):
        write(self.root, "lib/scratch/scratch.c", SOURCE + "this is not C;\n")
        code, output = self.check()
        self.assertEqual(code, 2, output)
        self.assertIn("unit-not-scanned", output)

    def test_the_same_member_in_the_baseline_passes(self):
        write(self.root, "lib/scratch/scratch.h", PLAIN_INT_HEADER)
        subprocess.run(["bash", os.path.join(GATE, "tools", "debt.sh"), "--cell", "simple", "--write-baseline", self.baseline,
                        "lib/scratch"], cwd=self.root, check=False, capture_output=True,
                       env=dict(os.environ, RIGOR_GATE_DIR=GATE, RIGOR_CLANG=CLANG, RIGOR_SYSROOT=SYSROOT))
        self.assertEqual(self.check()[0], 0)


FINDING = "stack-frame\t//lib/scratch:scratch\tlib/scratch/scratch.c:3\tscratch_total\t{}"
SECOND = "plain-integer-type\t//lib/scratch:scratch\tlib/scratch/scratch.h:9\tscratch_state\t{\"member\":\"small\"}"
OLD_DEBT = "1\t0\tstack-frame\t//lib/scratch:other\tlib/scratch/scratch.c\tscratch_total\t{}\n"


def count(rule, beyond, total=None):
    return f"count\t{rule}\t{beyond if total is None else total} findings, {beyond} beyond the baseline"


class BrokenReport(unittest.TestCase):
    """A stand-in for the gate's tool prints a planted report and ends with a planted code, so these need no toolchain."""

    def setUp(self):
        self.repository = Repository({"lib/scratch/BUCK": BUCK, "lib/scratch/scratch.h": HEADER, "lib/scratch/scratch.c": SOURCE})
        self.addCleanup(self.repository.close)
        self.scratch = self.repository.scratch
        write(self.repository.root, "lib/scratch/scratch.c", SOURCE + "\n")
        write(self.scratch, "baseline.tsv", OLD_DEBT)
        for program in ("gate/out/release/rigor", "clang"):
            write(self.scratch, program, "#!/bin/sh\n")
            os.chmod(os.path.join(self.scratch, program), 0o755)
        os.makedirs(os.path.join(self.scratch, "sysroot"))

    def check(self, code, *lines, text=None, before="", output=None):
        write(self.scratch, "report", text if text is not None else "".join(line + "\n" for line in lines))
        write(self.scratch, "gate/tools/debt.sh", f'{before}\ncat "{self.scratch}/report"\nexit {code}\n')
        environment = {"RIGOR_GATE_DIR": "gate", "RIGOR_CLANG": "clang", "RIGOR_SYSROOT": "sysroot", "DEBTCHECK_BASELINE": "baseline.tsv"}
        environment = {name: os.path.join(self.scratch, path) for name, path in environment.items()}
        if output is None:
            return run_debtcheck(self.repository.root, "base", environment=environment)
        with open(output, "w", encoding="utf-8") as handle:
            done = subprocess.run(["bash", SCRIPT, "base"], cwd=self.repository.root, stdout=handle, stderr=subprocess.PIPE, text=True,
                                  check=False, env=dict(os.environ, **environment))
        return done.returncode, done.stderr

    def assert_invalid(self, result, words):
        self.assertEqual(result[0], 2, result[1])
        self.assertIn(words, result[1])
        self.assertNotIn("no finding beyond the baseline", result[1])

    def test_a_whole_report_keeps_its_verdict(self):
        self.assertEqual(self.check(0)[0], 0)
        self.assertEqual(self.check(0, count("stack-frame", 0, 4))[0], 0)
        code, output = self.check(1, FINDING, count("stack-frame", 1))
        self.assertEqual(code, 0, output)
        self.assertIn("1 finding(s) beyond the baseline credited as old debt, 0 remaining", output)
        code, output = self.check(1, FINDING, SECOND, count("stack-frame", 1), count("plain-integer-type", 1))
        self.assertEqual(code, 1, output)
        self.assertIn("1 finding(s) beyond the baseline credited as old debt, 1 remaining", output)

    def test_code_1_with_an_empty_report_is_no_result(self):
        self.assert_invalid(self.check(1), "the tool ended with 1 and reported no finding")

    def test_code_1_with_counts_and_other_text_alone_is_no_result(self):
        self.assert_invalid(self.check(1, "no space is left", count("stack-frame", 0, 4)), "the tool ended with 1 and reported no finding")

    def test_a_report_without_its_counts_is_no_result(self):
        self.assert_invalid(self.check(1, FINDING), "the report is cut off: no count of stack-frame")

    def test_a_report_cut_in_the_middle_of_a_finding_is_no_result(self):
        self.assert_invalid(self.check(1, text=f"{FINDING}\n{SECOND[:40]}"), "the report is cut off: no count of stack-frame")

    def test_a_finding_that_is_missing_from_the_report_is_no_result(self):
        self.assert_invalid(self.check(1, FINDING, count("stack-frame", 1), count("plain-integer-type", 1)),
                            "the report is not whole: 0 of 1 finding(s) of plain-integer-type")

    def test_code_0_with_a_finding_or_a_count_beyond_is_no_result(self):
        self.assert_invalid(self.check(0, SECOND, count("plain-integer-type", 1)), "the tool ended with 0 and reported 1 finding(s)")
        self.assert_invalid(self.check(0, count("plain-integer-type", 1)), "0 of 1 finding(s) of plain-integer-type")

    def test_a_tool_that_was_stopped_is_no_result(self):
        self.assert_invalid(self.check(0, before="kill -KILL $$"), "the tool ended with 137")

    def test_a_disk_that_the_scans_filled_is_no_result(self):
        full = 'while [ $# -gt 0 ] && [ "$1" != --work ]; do shift; done\n[ $# -gt 0 ] || exit 0\nmkdir -p "$2"\nln -s /dev/full "${2%/*}/room"'
        self.assert_invalid(self.check(0, before=full), "is full: the result is not valid")

    def test_a_result_that_cannot_be_printed_is_no_result(self):
        self.assertEqual(self.check(1, FINDING, count("stack-frame", 1), output="/dev/full")[0], 2)
        self.assertEqual(self.check(0, output="/dev/full")[0], 2)


TWIN_PACKAGE_BUCK = 'load("@gate//rules:c.bzl", "c_library")\n\nc_library(\n    name = "twin",\n    srcs = ["twin.c"],\n' \
                    '    headers = [],\n    deps = [],\n)\n'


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

    def test_the_length_and_the_names_of_a_generated_file_are_left_out(self):
        finding = "file-length\t//lib/scratch:scratch\t{0}/scratch_text.c:501\t\t{{}} value=900\n"
        write(self.root, "lib/scratch/scratch.c", SOURCE + "\n")
        for folder, code in (("buck-out/v2/gen/simple/gen/lib/scratch", 0), ("lib/scratch", 1)):
            self.report(finding.format(folder) + count("file-length", 1) + "\n", 1)
            self.assertEqual(self.check()[0], code)


def twin_source(*names):
    return "#include <stdint.h>\n" + "".join(f"\nuint32_t {name}(const void *state);\n\nuint32_t {name}(const void *state)\n"
                                            "{\n    return state != 0 ? 1u : 0u;\n}\n" for name in names)


@unittest.skipUnless(HAVE_TOOLCHAIN, "the gate's debt tool and the pinned toolchain are not at the configured paths")
class Duplicates(unittest.TestCase):
    PACKAGES = ("lib/scratch/core", "lib/scratch/left", "lib/scratch/right")

    def setUp(self):
        files = {}
        for package in self.PACKAGES:
            files[f"{package}/BUCK"] = TWIN_PACKAGE_BUCK
            files[f"{package}/twin.c"] = twin_source("scratch_twin")
        self.repository = Repository(files)
        self.addCleanup(self.repository.close)
        self.root = self.repository.root
        self.baseline = os.path.join(self.repository.scratch, "baseline.tsv")
        subprocess.run(["bash", os.path.join(GATE, "tools", "debt.sh"), "--cell", "simple", "--write-baseline", self.baseline]
                       + list(self.PACKAGES), cwd=self.root, check=False, capture_output=True,
                       env=dict(os.environ, RIGOR_GATE_DIR=GATE, RIGOR_CLANG=CLANG, RIGOR_SYSROOT=SYSROOT))
        with open(self.baseline, encoding="utf-8") as handle:
            self.assertIn('scratch_twin\t{"locations":["lib/scratch/core/twin.c","lib/scratch/left/twin.c","lib/scratch/right/twin.c"]}',
                          handle.read())

    def touch(self, package, *names):
        write(self.root, f"{package}/BUCK", TWIN_PACKAGE_BUCK)
        write(self.root, f"{package}/twin.c", twin_source(*names) + "\n")

    def check(self):
        return run_debtcheck(self.root, "base", environment={"DEBTCHECK_BASELINE": self.baseline})

    def test_a_duplicate_seen_in_part_is_credited(self):
        self.touch("lib/scratch/core", "scratch_twin")
        self.touch("lib/scratch/left", "scratch_twin")
        code, output = self.check()
        self.assertEqual(code, 0, output)
        self.assertRegex(output, r'credited\tduplicate-definition\t.*scratch_twin\t\{"locations":\["lib/scratch/core/twin.c",'
                                 r'"lib/scratch/left/twin.c"\]\}\tcovered by the baseline locations .*right/twin.c')

    def test_a_duplicate_with_a_new_location_fails(self):
        self.touch("lib/scratch/core", "scratch_twin")
        self.touch("lib/scratch/added", "scratch_twin")
        code, output = self.check()
        self.assertEqual(code, 1, output)
        self.assertRegex(output, r"duplicate-definition\t.*scratch_twin\t.*lib/scratch/added/twin.c")
        self.assertNotIn("credited\tduplicate-definition", output)

    def test_a_new_duplicate_name_fails(self):
        self.touch("lib/scratch/core", "scratch_twin", "scratch_fresh")
        self.touch("lib/scratch/left", "scratch_twin", "scratch_fresh")
        code, output = self.check()
        self.assertEqual(code, 1, output)
        self.assertRegex(output, r"credited\tduplicate-definition\t.*scratch_twin\t")
        self.assertRegex(output, r"(?m)^duplicate-definition\t.*scratch_fresh\t")
        self.assertNotIn("credited\tduplicate-definition\t\t:\tscratch_fresh", output)

    def first_seen_together(self):
        subprocess.run(["bash", os.path.join(GATE, "tools", "debt.sh"), "--cell", "simple", "--write-baseline", self.baseline,
                        "lib/scratch/core"], cwd=self.root, check=False, capture_output=True,
                       env=dict(os.environ, RIGOR_GATE_DIR=GATE, RIGOR_CLANG=CLANG, RIGOR_SYSROOT=SYSROOT))
        with open(self.baseline, encoding="utf-8") as handle:
            self.assertNotIn("duplicate-definition", handle.read())
        write(self.root, "lib/scratch/core/notes.txt", "touched\n")
        write(self.root, "lib/scratch/left/notes.txt", "touched\n")

    def test_an_old_duplicate_seen_together_for_the_first_time_is_credited(self):
        self.first_seen_together()
        code, output = self.check()
        self.assertEqual(code, 0, output)
        self.assertRegex(output, r'credited\tduplicate-definition\t.*scratch_twin\t\{"locations":\["lib/scratch/core/twin.c",'
                                 r'"lib/scratch/left/twin.c"\]\}\tunchanged since base')
        self.assertIn("1 finding(s) beyond the baseline credited as old debt, 0 remaining", output)

    def test_a_duplicate_in_an_edited_file_still_fails(self):
        self.first_seen_together()
        write(self.root, "lib/scratch/left/twin.c", twin_source("scratch_twin") + "\n")
        code, output = self.check()
        self.assertEqual(code, 1, output)
        self.assertNotIn("credited\tduplicate-definition", output)

    def test_a_duplicate_after_a_buck_change_still_fails(self):
        self.first_seen_together()
        write(self.root, "lib/scratch/left/BUCK", TWIN_PACKAGE_BUCK + "\n")
        code, output = self.check()
        self.assertEqual(code, 1, output)
        self.assertNotIn("credited\tduplicate-definition", output)

if __name__ == "__main__":
    unittest.main()
