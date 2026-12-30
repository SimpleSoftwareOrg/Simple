"""Tests of tools/rulelist/rulelist.py: every reason to be red alone, in small invented trees with a commit `base`."""

import contextlib
import importlib.util
import io
import os
import pathlib
import subprocess
import sys
import tempfile
import unittest
import unittest.mock

HERE = pathlib.Path(__file__).resolve()
SPEC = importlib.util.spec_from_file_location("rulelist", HERE.parents[1] / "rulelist.py")
rulelist = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(rulelist)

GIT = dict(os.environ, GIT_CONFIG_GLOBAL=os.devnull, GIT_CONFIG_NOSYSTEM="1", GIT_AUTHOR_NAME="fixture",
           GIT_AUTHOR_EMAIL="fixture@example.invalid", GIT_COMMITTER_NAME="fixture",
           GIT_COMMITTER_EMAIL="fixture@example.invalid")
LIST, TABLE, TESTS = "apps/shop/rules/rules.tsv", "apps/shop/rules/shop_rules.c", "apps/shop/rules/tests/shop_rules_test.c"
PAID = "The payments of an order never exceed its price."
ONCE = "Money goes back once."
LINES = (f"orders\t1\tchecked\t{PAID}", f"orders\t2\tnot checked\t{ONCE}", "orders\t3\tended\tAn order has a name.")
ROWS = ('[SHOP_PAID] = {.part = "orders", .number = 1, .sentence = "The payments, all of them, never exceed.",\n'
        '                   .check = payments_never_exceed, .memory_bytes = sizeof(shop_prices)}',
        '[SHOP_ONCE] = {.part = "orders", .number = 2u, .sentence = "Once."}')
CASES = ("r1_payments_never_exceed_the_price",)
GOOD = "rulelist check: lists 1, rules 3: 1 checked, 1 not checked, 1 ended; findings 0\n"


def list_text(*lines):
    return "".join(line + "\n" for line in lines)


def table_text(*rows):
    head = '#include "apps/shop/rules/shop_rules.h"\n\nextern const apprules_rule shop_table[SHOP_RULES];\n'
    if not rows:
        return head
    return head + "const apprules_rule shop_table[SHOP_RULES] = {\n    " + ",\n    ".join(rows) + ",\n};\n"


def suite_text(*names):
    inner = ",\n            ".join('{"%s", t_%s}' % (name, name) for name in names)
    return f'#include "ctest/ctest.h"\n\nCTEST_SUITE("shop_rules",\n            {inner})\n'


def shop(lines=LINES, rows=ROWS, cases=CASES):
    return {LIST: list_text(*lines), TABLE: table_text(*rows), TESTS: suite_text(*cases)}


def write(root, files):
    for path, text in files.items():
        full = os.path.join(root, path)
        os.makedirs(os.path.dirname(full), exist_ok=True)
        with open(full, "wb") as handle:
            handle.write(text if isinstance(text, bytes) else text.encode("utf-8"))


def git(root, *words):
    subprocess.run(["git", "-C", root, *words], check=True, capture_output=True, env=GIT)


def call(root, *words):
    out, err = io.StringIO(), io.StringIO()
    with contextlib.redirect_stderr(err):
        code = rulelist.main(["--root", root, *words], out)
    return code, out.getvalue(), err.getvalue()


@contextlib.contextmanager
def tree(files, base=None):
    """A repository whose commit `base` holds the files `base` (the same files without it) and whose tree holds `files`."""
    with tempfile.TemporaryDirectory(prefix="rulelist-") as root:
        first = files if base is None else base
        write(root, {"README.md": "invented\n", **first})
        git(root, "init", "-q", "-b", "base")
        git(root, "add", "-A")
        git(root, "commit", "-q", "-m", "base")
        for path in set(first) - set(files):
            os.remove(os.path.join(root, path))
            with contextlib.suppress(OSError):
                os.removedirs(os.path.dirname(os.path.join(root, path)))
        write(root, files)
        yield root


class RuleList(unittest.TestCase):

    def check(self, files, base=None):
        with tree(files, base) as root:
            code, out, err = call(root, "check", "base")
        self.assertEqual("", err)
        return code, out

    def red(self, expected, files, base=None):
        """`expected`: the first two words of every finding, in their order."""
        code, out = self.check(files, base)
        lines = [line for line in out.split("\n") if line and not line.startswith("rulelist ")]
        self.assertEqual(expected, [line.partition(": ")[0] for line in lines], out)
        self.assertEqual(1 if expected else 0, code, out)
        return out

    def error(self, expected, files, *words):
        with tree(files) as root:
            code, out, err = call(root, *(words or ("check", "base")))
        self.assertEqual((2, ""), (code, out))
        self.assertIn(expected, err)

    def test_a_good_app_is_green(self):
        self.assertEqual((0, GOOD), self.check(shop()))

    def test_a_number_twice_in_one_part_is_red(self):
        self.red([f"number-used-twice {LIST}:4"], shop(lines=(*LINES, "orders\t3\tended\tAnother one.")), shop())
        self.red([], shop(lines=(*LINES, "payments\t3\tended\tAnother one.")))

    def test_every_break_of_the_form_is_red(self):
        for line in ("", "orders\t4\tended", "orders\t4\tended\tNo.\t", "orders\t04\tended\tNo.", "orders\t0\tended\tNo.",
                     "orders\t1000\tended\tNo.", "orders\t4\tEnded\tNo.", "orders\t4\tended\t", "orders\t4\tended\tNo. ",
                     "orders\t4\tended\t No.", "orders\t4\tended\tNo.\r", "orders\t4\tended\tNo\x7f.", "Orders\t4\tended\tNo.",
                     "orders.\t4\tended\tNo.", "orders.2x\t4\tended\tNo.", "p" * 65 + "\t4\tended\tNo.", "# a comment"):
            with self.subTest(line=line):
                self.red([f"list-form {LIST}:4"], shop(lines=(*LINES, line)), shop())

    def test_the_largest_values_are_in_form(self):
        self.red([], shop(lines=(*LINES, "p" * 64 + "\t999\tended\tÄ, 'ö' and \"ü\".")))

    def test_a_sentence_that_is_no_utf8_is_red(self):
        files = shop()
        files[LIST] = files[LIST].encode("utf-8") + b"orders\t4\tended\tNo \xff\xfe.\n"
        self.red([f"list-form {LIST}:4"], files, shop())

    def test_a_last_line_without_its_end_is_red(self):
        files = shop()
        files[LIST] = files[LIST][:-1]
        self.red([f"list-form {LIST}:3"], files, shop())

    def test_sixty_four_rules_fit(self):
        lines = [f"orders\t{number}\tnot checked\tRule {number}." for number in range(1, 65)]
        self.red([], shop(lines=(*lines, "orders\t65\tended\tOld."), rows=(), cases=()))
        self.red([f"too-many-rules {LIST}"], shop(lines=(*lines, "orders\t65\tnot checked\tNew."), rows=(), cases=()),
                 shop())

    def test_a_checked_rule_without_a_function_is_red(self):
        self.red([f"check-missing {LIST}:1"], shop(rows=ROWS[1:]))
        self.red([f"check-missing {LIST}:1"], shop(rows=('{.part = "orders", .number = 1, .check = NULL}', ROWS[1])))

    def test_a_checked_rule_without_a_test_is_red(self):
        for cases in ((), ("payments_never_exceed_the_price",), ("r11_payments",), ("r1payments",), ("other_r1_payments",)):
            with self.subTest(cases=cases):
                self.red([f"test-missing {LIST}:1"], shop(cases=cases))

    def test_only_tests_and_tables_of_the_rules_count(self):
        files = shop(rows=ROWS[1:], cases=())
        files["apps/shop/world/tests/world_test.c"] = suite_text(*CASES)
        files["apps/shop/rules/tests/invented.c"] = table_text(ROWS[0])
        self.red([f"check-missing {LIST}:1", f"test-missing {LIST}:1"], files)

    def test_what_stands_in_a_comment_does_not_count(self):
        files = shop()
        files[TABLE] = "/*\n" + table_text(ROWS[0]) + "*/\n" + table_text(ROWS[1])
        files[TESTS] = "// " + suite_text(*CASES).replace("\n", " ") + "\n" + suite_text("the_shop_opens")
        self.red([f"check-missing {LIST}:1", f"test-missing {LIST}:1"], files)

    def test_a_check_without_a_line_is_red(self):
        self.red([f"rule-not-in-list {TABLE}:8"], shop(rows=(*ROWS, '{.part = "orders", .number = 4, .check = four}')))
        self.red([f"rule-not-in-list {TABLE}:8"], shop(rows=(*ROWS, '{.part = "order", .number = 1, .check = one}')))

    def test_a_check_that_the_list_denies_is_red(self):
        self.red([f"check-not-said {TABLE}:7"], shop(rows=(ROWS[0], '{.part = "orders", .number = 2, .check = two}')))
        self.red([f"check-of-ended-rule {TABLE}:8"], shop(rows=(*ROWS, '{.part = "orders", .number = 3}')))
        self.red([f"table-row-twice {TABLE}:8"], shop(rows=(*ROWS, ROWS[0])))

    def test_a_rule_that_is_gone_is_red(self):
        self.red([f"rule-gone {LIST}"], shop(lines=LINES[:2]), shop())
        self.red([f"rule-gone {LIST}"] * 3, {TABLE: table_text()}, shop())

    def test_a_changed_sentence_needs_a_new_number(self):
        changed = (LINES[0], LINES[1].replace("once", "Once"), LINES[2])
        self.red([f"sentence-changed {LIST}:2"], shop(lines=changed), shop())
        renewed = (LINES[0], LINES[1].replace("not checked", "ended"), LINES[2], "orders\t4\tnot checked\tMoney goes back.")
        self.red([], shop(lines=renewed, rows=ROWS[:1]), shop())

    def test_a_list_that_goes_with_its_app_is_said(self):
        other = {path.replace("apps/shop", "apps/till"): text for path, text in shop().items()}
        code, out = self.check(other, shop())
        self.assertEqual((0, "rulelist check: apps/shop is gone, and with it a list of 3 rules\n" + GOOD), (code, out))

    def test_one_test_does_not_stand_for_two_parts(self):
        lines = (LINES[0], "shop.till\t1\tchecked\tThe till adds up.")
        rows = (ROWS[0], '{.part = "shop.till", .number = 1, .check = till_adds_up}')
        files = shop(lines=lines, rows=rows, cases=("r1_the_sums_are_right", "shop_till_r1_it_adds_up"))
        out = self.red([f"test-missing {LIST}:1", f"test-of-two-parts {TESTS}:4"], files)
        self.assertIn("r1_the_sums_are_right could be the test of orders R1 and of shop.till R1", out)
        self.red([], shop(lines=lines, rows=rows, cases=("orders_r1_the_sums_are_right", "shop_till_r1_it_adds_up")))

    def test_the_long_name_is_allowed_with_one_part(self):
        self.red([], shop(cases=("orders_r1_payments",)))

    def test_a_list_at_another_place_is_red(self):
        files = shop()
        files["apps/shop/world/rules/rules.tsv"] = list_text(LINES[0])
        self.red(["list-misplaced apps/shop/world/rules/rules.tsv"], files)

    def test_a_rule_without_a_check_is_shown_and_not_red(self):
        with tree({**shop(), "apps/desk/README.md": "a desk\n"}) as root:
            code, out, _ = call(root, "show")
            self.assertEqual(0, call(root, "check", "base")[0])
        self.assertEqual(0, code)
        self.assertEqual(
            "apps/shop\n"
            f"  orders  R1  {PAID}  checked      r1_payments_never_exceed_the_price\n"
            f"  orders  R2  {ONCE}                             not checked  -\n"
            "  orders  R3  An order has a name.                              ended        -\n"
            "rulelist show: without a list: desk\n"
            "rulelist show: lists 1, rules 3: 1 checked, 1 not checked, 1 ended\n", out)

    def test_a_list_that_says_too_much_is_not_believed(self):
        with tree(shop(cases=())) as root:
            code, out, _ = call(root, "show", "shop")
        self.assertEqual(0, code)
        self.assertIn(f"R1  {PAID}  not checked, the list is wrong  -\n", out)
        self.assertIn("rules 3: 0 checked, 2 not checked, 1 ended\n", out)

    def test_no_list_at_all_is_said(self):
        files = {"apps/desk/README.md": "a desk\n", "apps/club/README.md": "a club\n"}
        self.assertEqual((0, "rulelist check: without a list: club, desk\n"
                             "rulelist check: nothing judged, no app has a rule in a list; findings 0\n"), self.check(files))
        self.assertEqual((0, "rulelist check: nothing judged, no app has a rule in a list; findings 0\n"), self.check({}))

    def test_what_cannot_be_read_is_never_green(self):
        self.error("the part of this row must be a plain text", shop(rows=("{.part = SHOP, .number = 1}",)))
        self.error("the number of this row must be plain digits", shop(rows=('{.part = "orders", .number = SHOP_ONE}',)))
        self.error("the check of this row must be the name", shop(rows=('{.part = "orders", .number = 1, .check = 0}',)))
        self.error("a field of this row has no name", shop(rows=('{"orders", "Once.", once}',)))
        self.error("this row of the table cannot be read", shop(rows=("SHOP_ROW(1)",)))
        self.error("this bracket is never closed", {**shop(), TESTS: 'CTEST_SUITE("shop_rules", {"r1_a", t_a}'})
        self.error("is not UTF-8", {**shop(), TABLE: b"\xff\n"})
        self.error("git rev-parse failed", shop(), "check", "no-such-commit")
        self.error("apps/till/rules/rules.tsv is not there", shop(), "show", "till")

    def test_a_link_is_not_followed(self):
        with tree(shop()) as root:
            os.rename(os.path.join(root, LIST), os.path.join(root, "elsewhere.tsv"))
            os.symlink(os.path.join(root, "elsewhere.tsv"), os.path.join(root, LIST))
            code, out, err = call(root, "check", "base")
        self.assertEqual((2, ""), (code, out))
        self.assertIn(f"{LIST} is a link", err)

    def test_a_linked_folder_is_not_followed(self):
        for folder in ("apps/shop/rules", "apps"):
            with self.subTest(folder=folder), tree(shop()) as root:
                os.rename(os.path.join(root, folder), os.path.join(root, "elsewhere"))
                os.symlink(os.path.join(root, "elsewhere"), os.path.join(root, folder))
                for words in (("check", "base"), ("show",)):
                    code, out, err = call(root, *words)
                    self.assertEqual((2, ""), (code, out))
                    self.assertIn(f"error: {folder} is a link", err)

    def test_a_bad_base_list_is_never_green(self):
        cases = (
            ("no line feed", "orders\t1\tnot checked\tFirst.\norders\t2\tnot checked\tSecond.", {}),
            ("the part is no name", "Orders\t1\tnot checked\tFirst.\norders\t2\tnot checked\tSecond.\n",
             {LIST: "orders\t2\tnot checked\tSecond.\n"}),
            ("not UTF-8", b"orders\t1\tnot checked\tBad \xff.\n", {LIST: b""}),
        )
        for expected, before, now in cases:
            with self.subTest(expected=expected):
                with tree(now, {LIST: before}) as root:
                    code, out, err = call(root, "check", "base")
                self.assertEqual((2, ""), (code, out))
                self.assertIn(expected, err)
        with tempfile.TemporaryDirectory(prefix="rulelist-") as root:
            write(root, {"elsewhere.tsv": "orders\t1\tnot checked\tFirst.\n"})
            os.makedirs(os.path.join(root, os.path.dirname(LIST)), exist_ok=True)
            os.symlink(os.path.join(root, "elsewhere.tsv"), os.path.join(root, LIST))
            git(root, "init", "-q", "-b", "base")
            git(root, "add", "-A")
            git(root, "commit", "-q", "-m", "base")
            os.remove(os.path.join(root, LIST))
            code, out, err = call(root, "check", "base")
        self.assertEqual((2, ""), (code, out))
        self.assertIn("is a link", err)

    def test_a_directive_or_macro_in_a_table_is_never_green(self):
        bad_rows = (
            ("preprocessor directive", '{.part = "orders", .number = 1, .sentence = "First."\n#include "extra.inc"\n}'),
            ("the sentence of this row must be a plain text",
             '{.part = "orders", .number = 1, .sentence = "First." HIDDEN_CHECK}'),
            ("preprocessor directive", '{.part = "orders", .number = 1, .check_end = NULL\n#include "extra.inc"\n}'),
            ("the check_end of this row must be the name",
             '{.part = "orders", .number = 1, .check_end = NULL HIDDEN_CHECK}'),
            ("the memory_bytes of this row cannot be read",
             '{.part = "orders", .number = 1, .memory_bytes = sizeof(shop_prices) HIDDEN_CHECK}'),
            ("preprocessor directive", '#include "extra.inc"\n{.part = "orders", .number = 1}'),
            ("unknown field", '{.part = "orders", .number = 1, .extra = 1}'),
            ("stands twice", '{.part = "orders", .number = 1, .check = fn, .check = NULL}'),
        )
        for expected, row in bad_rows:
            with self.subTest(row=row):
                self.error(expected, shop(rows=(row,)))
        good = ('{.part = "orders", .number = 1, .sentence = "First. " "Second.", '
                '.check = pay, .check_end = end_fn, .memory_bytes = sizeof(shop_prices) * 2}')
        self.red([], shop(rows=(good, ROWS[1])))

    def test_the_size_of_a_memory_is_read_in_every_plain_form(self):
        row = '{.part = "orders", .number = 1, .check = pay, .memory_bytes = %s}'
        for size in ("64", "SHOP_BYTES", "sizeof shop_prices", "sizeof(shop_prices)", "sizeof(struct shop_price[4])",
                     "sizeof(shop.prices)", "(uint32_t)sizeof(shop_prices)", "(unsigned int)SHOP_BYTES", "(SHOP_BYTES)",
                     "(uint32_t)(SHOP_ORDERS * sizeof shop_price + 16)", "2 * (SHOP_BYTES - 8) / 4"):
            with self.subTest(size=size):
                self.red([], shop(rows=(row % size, ROWS[1])))
        for size in ("sizeof(shop_prices) HIDDEN", "sizeof shop_prices HIDDEN", "SHOP_BYTES HIDDEN", "64 HIDDEN",
                     "(SHOP_BYTES) HIDDEN", "(SHOP_BYTES HIDDEN)", "(uint32_t)SHOP_BYTES HIDDEN", "SHOP_BYTES(4)",
                     "SHOP_BYTES +", "sizeof", "sizeof()", "()", "(uint32_t)", '"64"'):
            with self.subTest(size=size):
                self.error("the memory_bytes of this row cannot be read", shop(rows=(row % size, ROWS[1])))

    def test_a_broken_table_index_is_never_green(self):
        for body in (
            "const apprules_rule t[] = { [0] };\n",
            "const apprules_rule t[] = { [0] = };\n",
            'const apprules_rule t[] = { [0] , {.part = "orders", .number = 1, .check = fn} };\n',
        ):
            with self.subTest(body=body):
                self.error("this row of the table cannot be read", {**shop(), TABLE: body})

    def test_rows_in_another_form_are_never_green(self):
        rows = '{{.part = "orders", .number = 4, .check = four}}'
        for text in (
            f"#define ROWS {rows}\nconst apprules_rule table[] = ROWS;\n",
            f"#define ROWS {rows}\nconst apprules_rule table[1] = ROWS;\n",
            f"const apprules_rule table[] ALIGNED = {rows};\n",
            f"#define ROWS = {rows}\nconst apprules_rule table[] ROWS;\n",
            f"const apprules_config shop = {{.table = (const apprules_rule[]){rows}}};\n",
            f"const apprules_config shop = {{.table = &(const apprules_rule){rows[1:-1]}}};\n",
            f"const apprules_rule one = {rows[1:-1]};\n",
            f"const apprules_config shop = {{.table = (apprules_rule const[]){rows}}};\n",
            f"const apprules_config shop = {{.table = &(apprules_rule const){rows[1:-1]}}};\n",
        ):
            with self.subTest(text=text):
                line = text.count("\n")
                self.error(f"{TABLE}:{line}: rows are read only from apprules_rule NAME[...]", {**shop(), TABLE: text})

    def test_every_table_of_a_declaration_is_read(self):
        rows = '{{.part = "orders", .number = 4, .check = four}}'
        for text in (f"apprules_rule const table[] = {rows};", f"const apprules_rule ALIGNED(8) table[] = {rows};",
                     f"const apprules_rule first[2], table[] = {rows};",
                     f"const apprules_rule *first = &other[2], table[] = {rows};",
                     f"#define KIND apprules_rule\n#define SIZE 1\nconst apprules_rule table[SIZE] = {rows};",
                     f"#define KIND apprules_rule\n#define SIZE 1\nconst KIND table[SIZE] = {rows};"):
            with self.subTest(text=text):
                files = shop()
                files["apps/shop/rules/more.c"] = text + "\n"
                self.red([f"rule-not-in-list apps/shop/rules/more.c:{text.count(chr(10)) + 1}"], files)

    def test_a_use_of_the_type_without_rows_stays_green(self):
        files = shop()
        files["apps/shop/rules/uses.c"] = (
            "extern const apprules_rule shop_table[SHOP_RULES];\n"
            "extern const apprules_rule shop_first[2], shop_second[2];\n"
            "static const apprules_rule *const SHOP_PLACES[] = {&shop_table[0]};\n"
            "static bool shop_fits(const apprules_rule table[], uint32_t count) {\n"
            "    const apprules_rule *rule = &table[count - 1], *other = table;\n"
            "    apprules_rule kept = table[0];\n"
            "    return rule != other && kept.number < sizeof(apprules_rule[2]);\n}\n")
        self.red([], files)

    def test_an_error_is_one_line(self):
        answer = subprocess.CompletedProcess([], 128, b"", b"fatal: no repository\nStopping here.\n")
        with tree(shop()) as root, unittest.mock.patch.object(rulelist.subprocess, "run", return_value=answer):
            code, out, err = call(root, "check", "base")
        self.assertEqual((2, ""), (code, out))
        self.assertEqual("rulelist check: error: git rev-parse failed: fatal: no repository Stopping here.\n", err)

    def test_a_folder_name_that_is_no_utf8_is_shown(self):
        with tree(shop()) as root:
            os.makedirs(os.path.join(os.fsencode(root), b"apps", b"\xff"))
            done = subprocess.run([sys.executable, "-I", "-B", rulelist.__file__, "--root", root, "check", "base"],
                                  capture_output=True, check=False)
        self.assertEqual((0, b""), (done.returncode, done.stderr))
        self.assertIn(b"without a list: \\udcff\n", done.stdout)


if __name__ == "__main__":
    unittest.main()
