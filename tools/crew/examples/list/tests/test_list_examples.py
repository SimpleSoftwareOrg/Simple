"""Tests of tools/crew/examples/list/list_examples.py on invented trees and on this one."""

import importlib.util
import io
import pathlib
import tempfile
import unittest

HERE = pathlib.Path(__file__).resolve()
SPEC = importlib.util.spec_from_file_location("list_examples", HERE.parents[1] / "list_examples.py")
list_examples = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(list_examples)
GOOD = {"02": "# Two: a list\n\nMore.\n", "01": "# One: a sum\n", "list": "no title\n", "003": "no title\n"}


def run(files):
    with tempfile.TemporaryDirectory() as root:
        for name, text in files.items():
            folder = pathlib.Path(root, "tools/crew/examples", name)
            folder.mkdir(parents=True)
            if text is not None:
                (folder / "README.md").write_text(text, encoding="utf-8")
        out, errors = io.StringIO(), io.StringIO()
        code = list_examples.main([root], out, errors)
        return code, out.getvalue(), errors.getvalue().replace(root, "ROOT")


class ListExamples(unittest.TestCase):
    def test_one_line_for_each_example_in_the_order_of_the_names(self):
        wanted = "tools/crew/examples/01: One: a sum\ntools/crew/examples/02: Two: a list\n"
        self.assertEqual(run(GOOD), (0, wanted, ""))

    def test_the_same_tree_gives_the_same_list(self):
        self.assertEqual(run(GOOD), run(dict(reversed(GOOD.items()))))

    def test_a_readme_without_a_first_line_is_named(self):
        for text in ("", "\n# Late\n", "One: a sum\n", "#\n", "# \n", "## One\n", None):
            with self.subTest(text=text):
                self.assertEqual(run({**GOOD, "02": text}), (2, "", "no first line: tools/crew/examples/02/README.md\n"))

    def test_a_tree_without_examples_is_an_error(self):
        self.assertEqual(run({}), (2, "", "no example below ROOT/tools/crew/examples\n"))

    def test_a_wrong_call_prints_the_usage(self):
        for arguments in ([], ["one", "two"]):
            out, errors = io.StringIO(), io.StringIO()
            self.assertEqual(list_examples.main(arguments, out, errors), 1)
            self.assertEqual((out.getvalue(), errors.getvalue()), ("", list_examples.__doc__))

    def test_every_example_of_this_repository_stands_in_the_list(self):
        root = HERE.parents[5]
        out, errors = io.StringIO(), io.StringIO()
        self.assertEqual((list_examples.main([str(root)], out, errors), errors.getvalue()), (0, ""))
        self.assertEqual([line.split(":")[0][-2:] for line in out.getvalue().splitlines()[:5]], ["01", "02", "03", "04", "05"])


if __name__ == "__main__":
    unittest.main()
