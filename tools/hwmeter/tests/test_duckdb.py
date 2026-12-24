import json
import os
import pathlib
import re
import shutil
import subprocess
import tempfile
import unittest

HERE = pathlib.Path(__file__).resolve().parent
README = HERE.parent / "README.md"
ALWAYS_EMPTY = "net_size_kib"

READER = """
import json
import sys

import duckdb

answer = duckdb.connect().execute(sys.argv[1])
types = [[column[0], str(column[1])] for column in answer.description]
print(json.dumps({"types": types, "rows": answer.fetchall()}))
"""


def tool(name):
    path = os.environ.get(name, "")
    if not path:
        raise unittest.SkipTest("set %s to run the DuckDB test" % name)
    return path


def header():
    printed = subprocess.run([tool("HWMETER"), "print", "box", "1", "/"], capture_output=True, text=True, timeout=30, check=True)
    return printed.stdout.splitlines()[0]


def query():
    return re.search(r"```sql\n(select .*?)\n```", README.read_text(), re.DOTALL).group(1)


def ask(text):
    command = [tool("HWMETER_UV"), "run", "--offline", "--no-project", "--with", "duckdb==2.0.1", "python", "-I", "-c", READER, text]
    result = subprocess.run(command, capture_output=True, text=True, timeout=120, check=False)
    assert result.returncode == 0, result.stderr
    return json.loads(result.stdout)


def invented(names, second):
    values = {name: str(second * 100 + place) for place, name in enumerate(names)}
    values.update({"at_ms": str(1767268800000 + second * 1000), "span_ms": "1000", "fold": "one", "seen": "1", "machine": "box"})
    values.update({"whole": "1", ALWAYS_EMPTY: ""})
    return ",".join(values[name] for name in names) + "\n"


class ReadmeQuery(unittest.TestCase):
    def setUp(self):
        self.work = pathlib.Path(tempfile.mkdtemp(prefix="hwmeter-", dir=os.environ.get("HWMETER_TEST_TMP", None)))
        self.addCleanup(shutil.rmtree, self.work, True)

    def test_the_list_in_the_readme_is_the_header(self):
        columns = re.findall(r"'([a-z0-9_]+)': '([A-Z]+)'", query())
        self.assertEqual([name for name, _ in columns], header().split(","))
        self.assertEqual([name for name, kind in columns if kind != "BIGINT"], ["fold", "machine"])

    def test_a_torn_folder_gives_exactly_the_whole_lines(self):
        first = header()
        names = first.split(",")
        lines = [invented(names, second) for second in range(6)]
        (self.work / "hw1s-20260101T120000000.csv").write_text(first + "\n" + "".join(lines[:3]))
        (self.work / "hw1s-20260101T120003000.csv").write_text(first + "\n" + "".join(lines[3:5]) + lines[5][:-20])
        (self.work / "hw1s-20260101T120005000.csv").write_text(first + "\n" + lines[5][:-2])
        (self.work / "hw1s-20260101T120006000.csv").write_text(first[:100])
        answer = ask(query().replace("hw1s-*.csv", str(self.work / "hw1s-*.csv")))
        self.assertEqual([name for name, _ in answer["types"]], names)
        kinds = {name: kind for name, kind in answer["types"]}
        self.assertEqual({name for name, kind in kinds.items() if kind != "BIGINT"}, {"fold", "machine"})
        self.assertEqual({kinds["fold"], kinds["machine"]}, {"VARCHAR"})
        rows = sorted(answer["rows"])
        written = [["" if value is None else str(value) for value in row] for row in rows]
        self.assertEqual(written, [line.rstrip("\n").split(",") for line in lines[:5]])
        self.assertEqual({row[names.index(ALWAYS_EMPTY)] for row in rows}, {None})


if __name__ == "__main__":
    unittest.main()
