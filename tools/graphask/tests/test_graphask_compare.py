"""Tests of tools/graphask/graphask-compare.

tests/fixtures holds what Buck2 printed for the tree in FILES (README, "graphask-compare": the commands,
with these three packages in the place of `simple//...`). Without GRAPHASK_BIN=/path/to/graphask a small
program with fixed answers stands in for graphask:
  python3 -I -B tools/graphask/tests/test_graphask_compare.py -v
"""

import copy
import json
import os
import pathlib
import subprocess
import tempfile
import unittest

HERE = pathlib.Path(__file__).resolve().parent
SCRIPT = HERE.parent / "graphask-compare"

FILES = {
    "lib/a/BUCK": (
        'load("@gate//rules:c.bzl", "c_library", "c_test")\n'
        'c_library(name = "a", srcs = ["a.c"], headers = ["a.h"])\n'
        'c_test(name = "a_test", srcs = ["a_test.c"], deps = [":a"])\n'
    ),
    "lib/a/a.h": "int alpha(void);\n",
    "lib/a/a.c": "int alpha(void) { return 1; }\n",
    "lib/a/a_test.c": "int beta(void) { return 0; }\n",
    "lib/b/BUCK": (
        'load("@gate//rules:c.bzl", "c_embed", "c_fuzz", "c_library")\n'
        'c_library(name = "b", srcs = ["b.c"], deps = ["gate//third_party/mbedtls:mbedtls"], exported_deps = ["//lib/a:a"])\n'
        'c_embed(name = "words", src = "words.txt", symbol = "words")\n'
        'c_fuzz(name = "b_fuzz", srcs = ["b_fuzz.c"], deps = [":b", ":words"])\n'
    ),
    "lib/b/b.c": "int gamma(void) { return 2; }\n",
    "lib/b/b_fuzz.c": "int delta(void) { return 3; }\n",
    "lib/b/words.txt": "ten\n",
    "lib/c/BUCK": (
        'load("@gate//rules:c.bzl", "c_binary")\n'
        'c_binary(name = "c", srcs = ["c.c"], deps = ["//lib/b:b"])\n'
    ),
    "lib/c/c.c": "int main(void) { return 0; }\n",
}

STAND_IN = '''#!/usr/bin/env python3
import pathlib, sys
if not pathlib.Path(sys.argv[1]).is_dir():
    sys.exit("graphask: cannot open directory")
OF_B = ["//lib/b:b", "//lib/b:b_fuzz", "//lib/b:words", "//lib/c:c"]
ANSWERS = {
    "targets": [
        "//lib/a:a\\tc_library", "//lib/a:a_test\\tc_test", "//lib/b:b\\tc_library",
        "//lib/b:b_fuzz\\tc_fuzz", "//lib/b:words\\tc_embed", "//lib/c:c\\tc_binary",
    ],
    "deps": [
        "//lib/a:a_test\\t//lib/a:a", "//lib/b:b\\t//lib/a:a", "//lib/b:b\\tgate//third_party/mbedtls:mbedtls",
        "//lib/b:b_fuzz\\t//lib/b:b", "//lib/b:b_fuzz\\t//lib/b:words", "//lib/c:c\\t//lib/b:b",
    ],
    "users lib/a": ["//lib/a:a", "//lib/a:a_test", "//lib/b:b", "//lib/b:b_fuzz", "//lib/c:c"],
    "users lib/b": OF_B,
    "users lib/c": ["//lib/c:c"],
    "tests lib/a lib/b lib/c": ["//lib/a:a_test"],
}
print("\\n".join(ANSWERS[" ".join(sys.argv[2:])]))
'''


def fixture(name):
    return json.loads((HERE / "fixtures" / name).read_text(encoding="utf-8"))


class GraphaskCompareTests(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory(prefix="graphask-cmp-")
        self.addCleanup(temp.cleanup)
        self.root = pathlib.Path(temp.name)
        self.repo = self.root / "repo"
        for name, content in FILES.items():
            path = self.repo / name
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text(content, encoding="utf-8")
        self.binary = os.environ.get("GRAPHASK_BIN")
        if not self.binary:
            stand_in = self.root / "stand_in.py"
            stand_in.write_text(STAND_IN, encoding="utf-8")
            stand_in.chmod(0o755)
            self.binary = str(stand_in)
        self.graph = fixture("uquery.json")
        self.users = fixture("users.json")

    def compare(self, *extra, repo=None):
        return subprocess.run(
            ["python3", "-I", "-B", str(SCRIPT), str(repo or self.repo), "--graphask", self.binary, *extra],
            capture_output=True,
            text=True,
            check=False,
        )

    def write(self, name, value):
        path = self.root / name
        path.write_text(value if isinstance(value, str) else json.dumps(value), encoding="utf-8")
        return str(path)

    def compare_graph(self, graph, *extra):
        path = self.write("graph.json", graph)
        return self.compare("--targets", path, "--deps", path, *extra)

    def assert_diffs(self, proc, expected):
        lines = proc.stdout.splitlines()
        self.assertEqual(lines[:-1], expected, proc.stderr)
        self.assertIn(f"differences={len(expected)} ", lines[-1])
        self.assertEqual(proc.returncode, 1 if expected else 0)

    def assert_refused(self, proc, words):
        self.assertEqual((proc.returncode, proc.stdout), (2, ""))
        self.assertIn(words, proc.stderr)

    def test_what_buck2_printed_has_no_difference(self):
        fixtures = HERE / "fixtures"
        for graph in ("uquery.json", "targets.json"):
            with self.subTest(graph=graph):
                proc = self.compare(
                    "--targets", str(fixtures / graph), "--deps", str(fixtures / graph),
                    "--users", str(fixtures / "users.json"), "--tests", str(fixtures / "tests.json"),
                )
                self.assert_diffs(proc, [])
                self.assertEqual(proc.stdout, "SUMMARY questions=6 differences=0 users=checked tests=checked\n")

    def test_a_forgotten_edge_is_found(self):
        self.graph["simple//lib/c:c"]["deps"].append("simple//lib/a:a")
        self.assert_diffs(self.compare_graph(self.graph), ["DIFF deps only-tool //lib/c:c //lib/a:a"])
        self.graph["simple//lib/c:c"]["deps"] = ["simple//lib/a:a"]
        self.assert_diffs(
            self.compare_graph(self.graph),
            ["DIFF deps only-graphask //lib/c:c //lib/b:b", "DIFF deps only-tool //lib/c:c //lib/a:a"],
        )

    def test_edges_of_a_fuzz_target_and_of_a_test(self):
        self.graph["simple//lib/b:b_fuzz__bin"]["deps"].append("simple//lib/a:a")
        self.graph["simple//lib/a:a_test"]["deps"].append("root//ctest:perf")
        self.graph["simple//lib/c:c"]["deps"].append("root//ctest:ctest")
        self.assert_diffs(self.compare_graph(self.graph), [
            "DIFF deps only-tool //lib/a:a_test gate//ctest:perf",
            "DIFF deps only-tool //lib/b:b_fuzz //lib/a:a",
            "DIFF deps only-tool //lib/c:c gate//ctest:ctest",
        ])

    def test_unknown_types_stay_differences(self):
        self.graph["simple//lib/a:a"]["buck.type"] = "c_library"
        self.graph["simple//lib/c:made"] = {"buck.type": "genrule"}
        diffs = self.compare_graph(self.graph).stdout.splitlines()
        self.assertIn("DIFF targets kind //lib/a:a graphask=c_library tool=unknown:c_library", diffs)
        self.assertIn("DIFF targets only-tool //lib/c:made unknown:genrule", diffs)

    def test_kinds_and_missing_targets_are_differences(self):
        self.graph["simple//lib/c:c"]["buck.type"] = "cxx_library"
        del self.graph["simple//lib/c:c_needed"]
        del self.graph["simple//lib/b:words__gen"]
        self.graph["simple//lib/c:extra"] = {"buck.type": "cxx_test"}
        self.assert_diffs(self.compare_graph(self.graph), [
            "DIFF targets kind //lib/b:words graphask=c_embed tool=c_library",
            "DIFF targets kind //lib/c:c graphask=c_binary tool=c_library",
            "DIFF targets only-tool //lib/c:extra c_test",
        ])
        graph = fixture("uquery.json")
        kept = {label: row for label, row in graph.items() if not label.startswith("simple//lib/c:")}
        self.assert_diffs(self.compare_graph(kept), [
            "DIFF targets only-graphask //lib/c:c c_binary",
            "DIFF deps only-graphask //lib/c:c //lib/b:b",
        ])

    def test_a_wrapper_needs_its_owner(self):
        for label, kind in (
            ("lonely_facts", "c_facts"),
            ("lonely_facts_san", "c_san_facts"),
            ("c_mutsrc", "mutsrc"),
            ("c__gen", "c_embed_gen"),
            ("c_coverage", "cov_report"),
            ("c_results", "ctest_results"),
            ("lonely_needed", "needed_product"),
            ("c_other", "c_facts"),
        ):
            with self.subTest(label=label):
                graph = copy.deepcopy(self.graph)
                graph[f"simple//lib/c:{label}"] = {"buck.type": kind}
                self.assert_diffs(self.compare_graph(graph), [f"DIFF targets only-tool //lib/c:{label} unknown:{kind}"])
        for label, buck_type, kind in (("c__bin", "cxx_binary", "c_binary"), ("c__facts_unit", "cxx_library", "c_library")):
            with self.subTest(label=label):
                graph = copy.deepcopy(self.graph)
                graph[f"simple//lib/c:{label}"] = {"buck.type": buck_type}
                self.assert_diffs(self.compare_graph(graph), [f"DIFF targets only-tool //lib/c:{label} {kind}"])

    def test_the_twin_of_a_test_belongs_to_the_test(self):
        self.graph["simple//lib/a:a_test__bin"] = {
            "buck.type": "cxx_binary",
            "deps": ["simple//lib/a:a", "root//ctest:ctest"],
        }
        self.assert_diffs(self.compare_graph(self.graph), [])

    def test_users_and_tests_differences(self):
        self.users["simple//lib/c:"].append("simple//lib/a:a_test_facts")
        self.users["simple//lib/b:"].remove("simple//lib/b:words")
        self.users["simple//lib/a:"] = [label for label in self.users["simple//lib/a:"] if ":c" not in label]
        self.users["simple//lib/a:"].append("simple//lib/z:z")
        proc = self.compare_graph(
            self.graph,
            "--users", self.write("users.json", self.users),
            "--tests", self.write("tests.json", ["simple//lib/c:c_test"]),
        )
        self.assert_diffs(proc, [
            "DIFF users package=lib/a only-graphask //lib/c:c",
            "DIFF users package=lib/a only-tool //lib/z:z",
            "DIFF users package=lib/c only-tool //lib/a:a_test",
            "DIFF tests only-graphask //lib/a:a_test",
            "DIFF tests only-tool //lib/c:c_test",
        ])

    def test_the_drawn_packages_are_enough(self):
        seen = set()
        for seed in range(12):
            draw = ("--seed", str(seed), "--sample", "2")
            printed = self.compare("--draw", *draw)
            drawn = printed.stdout.splitlines()
            self.assertEqual((printed.returncode, len(drawn), drawn), (0, 2, sorted(drawn)), printed.stderr)
            seen.add(tuple(drawn))
            users = self.write("users.json", {package: self.users[package] for package in drawn})
            proc = self.compare_graph(self.graph, "--users", users, *draw)
            self.assert_diffs(proc, [])
            self.assertIn("SUMMARY questions=4 ", proc.stdout)
        self.assertGreater(len(seen), 1)
        self.assertEqual(self.compare("--draw").stdout, "simple//lib/a:\nsimple//lib/b:\nsimple//lib/c:\n")

    def test_users_of_other_packages_are_refused(self):
        everything = self.write("users.json", self.users)
        self.assert_refused(self.compare_graph(self.graph, "--users", everything, "--sample", "2"), "--draw")
        del self.users["simple//lib/b:"]
        self.assert_refused(self.compare_graph(self.graph, "--users", self.write("users.json", self.users)), "'lib/b'")
        self.users["simple//lib/b:"] = {"$error": "Error evaluating expression"}
        failed = self.compare_graph(self.graph, "--users", self.write("users.json", self.users))
        self.assert_refused(failed, "Error evaluating expression")

    def test_duplicates_are_refused(self):
        row = '{"buck.type": "cxx_library"}'
        self.assert_refused(self.compare_graph(f'{{"simple//lib/a:a": {row}, "simple//lib/a:a": {row}}}'), "duplicate")
        self.assert_refused(self.compare_graph(f'{{"simple//lib/a:a": {row}, "//lib/a:a": {row}}}'), "duplicate")
        rows = fixture("targets.json")
        self.assert_refused(self.compare_graph([*rows, rows[0]]), "duplicate")
        self.users["//lib/a"] = []
        self.assert_refused(self.compare_graph(self.graph, "--users", self.write("users.json", self.users)), "duplicate")

    def test_bad_input_is_refused(self):
        for bad in ("", "{broken", "3", '{"simple//lib/a:a": {}}', '{"lib/a": {"buck.type": "cxx_library"}}',
                    '[{"name": "a", "buck.type": "cxx_library"}]',
                    '{"simple//lib/a:a": {"buck.type": "cxx_library", "deps": "simple//lib/b:b"}}'):
            with self.subTest(bad=bad):
                self.assert_refused(self.compare_graph(bad), "graph.json: ")
        self.assert_refused(self.compare("--targets", "/no/such/file", "--deps", "/no/such/file"), "/no/such/file")
        self.assert_refused(self.compare("--targets", "x"), "--deps")
        self.assert_refused(self.compare("--draw", "--sample", "-1"), "--sample")
        self.assert_refused(self.compare("--draw", repo=self.root / "gone"), "graphask targets failed")


if __name__ == "__main__":
    unittest.main()
