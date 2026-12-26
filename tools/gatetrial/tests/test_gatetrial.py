"""Each case of run.sh as one test, so that whoever runs the Python tests runs these too."""

import pathlib
import subprocess
import unittest

RUN = pathlib.Path(__file__).resolve().parent / "run.sh"


def call(*words):
    return subprocess.run(["bash", str(RUN), *words], capture_output=True, text=True, check=False, timeout=60)


class GatetrialTest(unittest.TestCase):
    def test_the_list_holds_every_case(self):
        text = RUN.read_text("utf-8")
        self.assertEqual(call("--list").stdout.split(), [line[5 : line.index("(")] for line in text.splitlines() if line.startswith("case_")])


def one(name):
    def test(self):
        done = call(name)
        self.assertEqual((done.returncode, done.stdout), (0, f"ok {name}\n"), done.stderr)

    return test


for case in call("--list").stdout.split():
    setattr(GatetrialTest, "test_" + case, one(case))

if __name__ == "__main__":
    unittest.main()
