"""Shared invented tree and tool outputs for the checkrows tests."""

import json
import pathlib
import subprocess
import sys

HERE = pathlib.Path(__file__).resolve().parent
TOOL_DIR = HERE.parent
EXAMPLES = HERE / "examples"
SCRIPT = TOOL_DIR / "checkrows.py"

sys.path.insert(0, str(TOOL_DIR))

import checkrows
import row_said
import row_version

BUCK = '''load("@gate//rules:c.bzl", "c_fuzz", "c_library", "c_test")

KIT = ["tests/due_kit.c"]

c_library(name = "due", srcs = ["src/due.c"], headers = ["due.h"])

c_test(name = "due_at_test", srcs = ["tests/due_at_test.c"] + KIT, deps = [":due"])

c_test(name = "due_end_test", srcs = ["tests/due_end_test.c"], deps = [":due"])

c_fuzz(name = "due_fuzz", srcs = ["tests/due_fuzz.c"], deps = [":due"])
'''

FILES = {
    "lib/ds/due/BUCK": BUCK,
    "lib/ds/due/due.h": "int due(void);\n",
    "lib/ds/due/src/due.c": "int due(void) { return 1; }\n",
    "lib/ds/due/tests/due_at_test.c": "at\n",
    "lib/ds/due/tests/due_end_test.c": "end\n",
    "lib/ds/due/tests/due_fuzz.c": "fuzz\n",
    "lib/ds/due/tests/due_kit.c": "kit\n",
    "lib/ds/due/tests/due_kit.h": "kit head\n",
    "gate/gate/order.txt": "clone\nstructure\n",
    "tools/evlock.py": "import sys\n",
    "tools/evborders.py": "import sys\nimport evlock  # noqa\n",
    "tools/evlimits.py": "import evlock\n",
    "tools/debtcheck.sh": "true\n",
    "tools/tagtypedefs.py": "import re\n",
    "tools/checks/corners.tsv": "# made up\n1\t.\there\n2\tlib/ds\there\n3\tlib/fmt\there\n",
}

PASS = '{"id":"due/%s","status":"pass","asserts":2,"reason":""}\n'
FAIL = '{"id":"due/%s","status":"fail","asserts":1,"reason":"tests/due_at_test.c:9: 3 is not 4"}\n'
GREEN_RESULTS = PASS % "at_noon" + PASS % "at_night" + '{"summary":{"total":2,"passed":2}}\n'
RED_RESULTS = PASS % "at_noon" + FAIL % "at_night" + '{"summary":{"total":2,"passed":1}}\n'

SUMS = [
    "evlock lint: 9 field arrays and 7 entries in 2 catalog sources checked, 0 findings",
    "evlock check: 2 catalogs with 7 entries checked against their lock files, 0 findings",
    "evlock grows: 2 catalog lock files of base main (0123456789ab) compared (*.lock under tests/ are fixtures), 0 findings",
    "evborders: 4 packages with 9 targets (0 test kits), 1 glue files, 2 catalog directories checked, the largest package lib/ds/due with 90 code lines; "
    "0 legacy packages under no legacy root not checked; 0 findings",
    "evlimits: 8 files under checked paths (3 in tests/) with 9 function definitions checked; 0 files under exempt paths and 0 unscoped files of base main "
    "not checked; 0 of 0 listed fragments not parsed; 0 of 0 allow entries in use; 0 findings",
    "debtcheck: no package touched against main, nothing to judge",
    "tagtypedefs: 8 files, 0 untagged, 0 refused, 0 pointer-or-array, 0 array typedefs",
]

HOUSE_GOOD = "\n".join([
    *SUMS[:3],
    "application 'demo': apps/demo not present, not checked",
    *SUMS[3:],
    "wave5-check: 7 of 7 checks passed against main",
]) + "\n"

CALL = "wave5-check: '-I -B /made/up/tools/%s' exited 1"
DEBT = "function-length\tlib/ds/due:due\tlib/ds/due/src/due.c:%d\t%s\t{\"limit\":50} value=%d"

HOUSE_RED = "\n".join([
    *SUMS[:3],
    "raw-call lib/ds/due/src/due.c:4: read() is called",
    "raw-call lib/ds/due/src/due.c:9: write() is called",
    SUMS[3].replace("; 0 findings", "; 2 findings"),
    CALL % "evborders.py --root /made/up",
    SUMS[4],
    "debtcheck: 1 package(s) touched against main: lib/ds/due",
    DEBT % (12, "due_at", 61),
    DEBT % (90, "due_end", 55),
    "count\tfunction-length\t3 findings, 2 beyond the baseline",
    "credited\t" + DEBT % (90, "due_end", 55) + "\told debt of lib/ds/due:due",
    "debtcheck: 1 finding(s) beyond the baseline credited as old debt, 1 remaining",
    "debtcheck: findings beyond tools/debt/baseline.tsv: fix them; the baseline only shrinks",
    "wave5-check: '/made/up/tools/debtcheck.sh main' exited 1",
    "untagged lib/ds/due/due.h:3: struct due_row",
    "array-typedef lib/ds/due/due.h:8: due_rows",
    SUMS[6].replace("0 untagged", "1 untagged").replace("0 array", "1 array"),
    CALL % "tagtypedefs.py --root /made/up --check lib apps systems tools",
    "wave5-check: 3 of 7 checks failed against main",
]) + "\n"

KEY = row_said.finding_key("function-length", "lib/ds/due:due", "lib/ds/due/src/due.c", "due_at")

GATE_LINES = "".join(json.dumps(row) + "\n" for row in [
    {
        "check": "structure",
        "version": "ab" * 32,
        "said": "red",
        "ms": 412,
        "cpu_ms": 390,
        "findings": [{
            "key": KEY,
            "rule": "function-length",
            "module": "lib/ds/due:due",
            "file": "lib/ds/due/src/due.c",
            "function": "due_at",
        }],
    },
    {
        "check": "clone",
        "version": "cd" * 32,
        "said": "nothing",
        "ms": 3,
        "cpu_ms": 2,
        "findings": [],
    },
])

COMMON_OPTIONS = [
    "--tree", "11" * 32,
    "--question", "22" * 32,
    "--judge", "33" * 32,
    "--edit", "7",
    "--run", "run-4",
    "--project", "simple",
    "--model", "made-up",
    "--place", "edit",
    "--changed", "product,test",
    "--time", "1767225600000",
]

SAMPLE_VALUES = {
    "tree": "11" * 32,
    "question": "22" * 32,
    "judge": "33" * 32,
    "edit": "7",
    "run": "run-4",
    "item": "-",
    "required": "1",
    "stored": "0",
    "project": "simple",
    "model": "made-up",
    "place": "edit",
    "changed": "product,test",
    "time": "1767225600000",
    "drawn": "-",
}


def tree(root, changed=()):
    for name, text in {**FILES, **dict(changed)}.items():
        path = pathlib.Path(root) / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(text)


def run_cli(*args, cwd=None):
    return subprocess.run(
        [sys.executable, "-I", "-B", str(SCRIPT), *(str(arg) for arg in args)],
        cwd=cwd,
        capture_output=True,
        text=True,
        check=False,
    )


def sample_block():
    timed = row_said.Timed(row_said.Said(row_said.GREEN, row_said.collections.Counter()), "a" * 64, "10", "20")
    run = checkrows.Run(*timed, "always", "2")
    text, _ = checkrows.block_text(SAMPLE_VALUES, {"lib/ds/due:due_at_test": run})
    return text
