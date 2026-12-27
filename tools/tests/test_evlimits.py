"""Tests of tools/evlimits.py: every finding of plan/wave5.md section 2 fails one fixture and its twin at the limit
passes; the measures agree with gate/docs/structure.md on tricky code; whatever it cannot parse is exit 2."""

import contextlib
import json
import os
import select
import subprocess
import sys
import tempfile
import unittest
import unittest.mock

from fixturetree import FIXTURES, Tree, evlock, names, run_main
import evlimits

CASES = os.path.join(FIXTURES, "limits", "cases")
SOURCE = "lib/mod/sample/src/sample_case.c"
HEADER = "lib/mod/sample/sample_case.h"
TEST = "lib/mod/sample/tests/sample_case_test.c"
SCOPES = "tools/evscopes.toml"
CHECKED = 'checked = ["lib/rt/evcat", "lib/mod", "apps"]'
EXEMPT = 'exempt = ["lib/rt/ev", "gate"]'
FRAGMENT = "apps/demo/app/demo_rows_more.h"
FRAGMENT_ROWS = ("#ifndef APPS_DEMO_APP_DEMO_ROWS_MORE_H\n#define APPS_DEMO_APP_DEMO_ROWS_MORE_H\n\n"
                 "    {.name = \"more\", .order = 15},\n    &demo_system,\n\n#endif\n")


def fragments(*paths):
    """An edit that lists `paths` in [limits] fragments."""
    return edit(SCOPES, EXEMPT, EXEMPT + "\nfragments = " + json.dumps(list(paths)))


def case(name):
    with open(os.path.join(CASES, name), encoding="utf-8") as handle:
        return handle.read()


def allow(reason="its signature is fixed by an interface it implements", **keys):
    """An edit that appends one [[limits.allow]] entry to the scope file."""
    keys["reason"] = reason
    lines = "".join(f"{key} = {json.dumps(value)}\n" for key, value in keys.items())
    return edit(SCOPES, EXEMPT, EXEMPT + "\n\n[[limits.allow]]\n" + lines)


def place(relative, name):
    return ("write", relative, case(name))


def edit(relative, old, new):
    return ("edit", relative, old, new)


@contextlib.contextmanager
def limits_tree(edits=()):
    """The fixture tree committed as the revision `base`, then `edits` applied to its work tree."""
    with tempfile.TemporaryDirectory(prefix="t522b-") as scratch:
        built = Tree(scratch, os.path.join("limits", "tree"))
        built.commit()
        built.apply(edits)
        yield built


def check(built):
    return evlimits.run(built.root, "base")


def suite_text(lines):
    rows = [f'    {{"case_{index}", t_one_is_one}},' for index in range(lines - 2)]
    return (case("ctest_used_in_test.c").split("CTEST_SUITE")[0] + 'CTEST_SUITE("sample_case",\n' + "\n".join(rows) +
            '\n    {"last", t_one_is_one})\n')


FAILING = [
    ("function-length", [place(SOURCE, "body_21_lines.c")]),
    ("function-length", [place(TEST, "test_body_31_lines.c")]),
    ("function-length", [("write", TEST, suite_text(31))]),
    ("statement-count", [place(SOURCE, "statements_21.c")]),
    ("statement-count", [place(TEST, "test_statements_31.c")]),
    ("parameter-count", [place(SOURCE, "parameters_5.c")]),
    ("nesting-depth", [place(SOURCE, "nesting_4.c")]),
    ("cyclomatic-complexity", [place(SOURCE, "cyclomatic_11.c")]),
    ("file-length", [place(SOURCE, "file_501_lines.c")]),
    ("line-length", [place(SOURCE, "line_161.c")]),
    ("comment", [place(SOURCE, "comment_line.c")]),
    ("comment", [place(SOURCE, "comment_block.c")]),
    ("comment", [place("lib/rt/evcat/src/evcat_case.c", "comment_line.c")]),
    ("macro", [place(HEADER, "second_define.h")]),
    ("macro", [place(HEADER, "pragma_once.h")]),
    ("macro", [place(SOURCE, "function_like_macro.c")]),
    ("macro", [place(SOURCE, "conditional.c")]),
    ("macro", [place(SOURCE, "guard_in_source.c")]),
    ("macro", [place(TEST, "ctest_defined_in_test.c")]),
    ("macro", [place(SOURCE, "ctest_used_in_product.c")]),
    ("short-name", [place(SOURCE, "short_parameter.c")]),
    ("short-name", [place(SOURCE, "short_local.c")]),
    ("short-name", [place(SOURCE, "short_loop_index.c")]),
    ("short-name", [place(SOURCE, "short_field.c")]),
    ("short-name", [place(SOURCE, "short_function.c")]),
    ("short-name", [place(SOURCE, "short_type.c")]),
    ("short-name", [place(SOURCE, "short_tag.c")]),
    ("short-name", [place(SOURCE, "short_enum_constant.c")]),
    ("short-name", [place(SOURCE, "short_label.c")]),
    ("short-name", [place(SOURCE, "fixed_parameter_moved.c")]),
    ("file-without-limits-scope", [place("lib/newtier/thing/thing.c", "clean_source.c")]),
    ("file-without-limits-scope", [place("lib/rt/evx/evx.c", "clean_source.c")]),
    ("file-without-limits-scope", [place("tools/sample_case.h", "guard_header.h")]),
]
PASSING = [
    [place(SOURCE, "body_20_lines.c")],
    [place(TEST, "test_body_30_lines.c")],
    [place(TEST, "body_21_lines.c")],
    [("write", TEST, suite_text(30))],
    [place(SOURCE, "statements_20.c")],
    [place(TEST, "test_statements_30.c")],
    [place(TEST, "statements_21.c")],
    [place(SOURCE, "parameters_4.c")],
    [place(SOURCE, "nesting_3.c")],
    [place(SOURCE, "cyclomatic_10.c")],
    [place(SOURCE, "file_500_lines.c")],
    [place(SOURCE, "line_160.c")],
    [place(SOURCE, "comment_lookalikes.c")],
    [place(HEADER, "guard_header.h")],
    [place(TEST, "ctest_used_in_test.c")],
    [place(SOURCE, "three_letter_names.c")],
    [place(SOURCE, "fixed_parameter.c")],
    [place(SOURCE, "tricky_lexing.c")],
    [place(SOURCE, "else_if_chain.c")],
    [place(SOURCE, "decisions.c")],
    [place(SOURCE, "nested_switch.c")],
    [place("lib/rt/ev/src/ev_more.c", "comment_line.c")],
    [place("lib/old/legacy/legacy.c", "comment_block.c")],
    [place("apps/demo/app/demo_app.c", "clean_source.c")],
]
UNPARSABLE = [
    ("unterminated_comment.c", 4),
    ("unbalanced_brace.c", 4),
    ("old_style_definition.c", 2),
    ("statement_expression.c", 2),
    ("splice_outside_directive.c", 1),
    ("stray_character.c", 2),
]
INPUT_ERRORS = [
    [("remove", SCOPES)],
    [("write", SCOPES, "[legacy]\nroots = []\n")],
    [edit(SCOPES, "[limits]", "[limits")],
    [edit(SCOPES, EXEMPT, EXEMPT + '\nextra = ["lib"]')],
    [edit(SCOPES, EXEMPT, 'exempt = "lib/rt/ev"')],
    [edit(SCOPES, CHECKED, 'checked = []')],
    [edit(SCOPES, CHECKED, 'checked = ["lib/rt/evcat", "lib/mod", "../apps"]')],
    [edit(SCOPES, CHECKED, 'checked = ["lib/rt/evcat", "lib/mod", "apps/"]')],
    [edit(SCOPES, CHECKED, 'checked = ["lib/rt/evcat", "lib/mod", "lib/mod"]')],
    [edit(SCOPES, CHECKED, 'checked = ["lib/rt/evcat", "lib/mod", "lib/rt/ev"]')],
    [edit(SCOPES, EXEMPT, 'exempt = ["lib/rt/ev", "gate", "lib/mod"]')],
    [allow(file=SOURCE, function="sample_scale", measure="parameter-count", allowed=4)],
    [allow(file=SOURCE, function="sample_scale", measure="short-name", allowed=5)],
    [allow(file=SOURCE, function="sample_scale", measure=["parameter-count"], allowed=5)],
    [allow(file=SOURCE, function="sample_scale", measure="parameter-count", allowed=True)],
    [allow(file=SOURCE, function="sample_scale", measure="parameter-count", allowed="5")],
    [allow(file=SOURCE, function="sample_scale", measure="parameter-count", allowed=5, reason="")],
    [allow(file="../sample.c", function="sample_scale", measure="parameter-count", allowed=5)],
    [allow(file=SOURCE, function="sample scale", measure="parameter-count", allowed=5)],
    [allow(file=SOURCE, function="sample_scale", measure="parameter-count", allowed=5, extra="x")],
    [allow(file=TEST, function="t_sum", measure="statement-count", allowed=30)],
    [allow(file=SOURCE, function="sample_scale", measure="parameter-count", allowed=5),
     allow(file=SOURCE, function="sample_scale", measure="parameter-count", allowed=6)],
    [edit(SCOPES, EXEMPT, EXEMPT + '\nallow = 1')],
    [edit(SCOPES, EXEMPT, EXEMPT + '\nfragments = "apps/demo/app/demo_rows_more.h"')],
    [fragments("apps/demo/app/demo_rows_more.c")],
    [fragments("../apps/demo_rows_more.h")],
    [fragments(FRAGMENT, FRAGMENT)],
    [("remove", "gate/ctest/ctest.h")],
    [("write", "gate/ctest/ctest.h", "#ifndef CTEST_H\n#define CTEST_H\n#endif\n")],
    [("write", SOURCE, "int sample_\u00e9t\u00e9(void);\n")],
]


def measured(name, macros=None):
    lexed = evlimits.Lexer(case(name), name).run()
    return {function.name: function for function in evlimits.Parser(lexed.tokens, name, macros or {}).unit().functions}


class Findings(unittest.TestCase):

    def test_each_failing_fixture_fails_with_exactly_its_finding(self):
        for position, (finding, edits) in enumerate(FAILING):
            with self.subTest(case=position, finding=finding), limits_tree(edits) as built:
                findings, _ = check(built)
                self.assertEqual(names(findings), {finding}, findings)
                self.assertEqual(run_main(evlimits.main, ["--root", built.root, "base"])[0], evlock.EXIT_FINDINGS)

    def test_each_twin_at_the_limit_passes(self):
        for position, edits in enumerate(PASSING):
            with self.subTest(case=position), limits_tree(edits) as built:
                self.assertEqual(check(built)[0], [])

    def test_the_sample_tree_passes_and_says_what_it_checked(self):
        with limits_tree() as built:
            code, output = run_main(evlimits.main, ["--root", built.root, "base"])
            self.assertEqual(code, evlock.EXIT_CLEAN, output)
            self.assertIn("evlimits: 5 files under checked paths (1 in tests/) with 4 function definitions checked; "
                          "3 files under exempt paths and 1 unscoped files of base base not checked; 0 of 0 listed fragments "
                          "checked; 0 of 0 allow entries in use; 0 findings",
                          output)

    def test_a_finding_names_the_function_its_measure_value_and_limit(self):
        with limits_tree([place(SOURCE, "body_21_lines.c")]) as built:
            code, output = run_main(evlimits.main, ["--root", built.root, "base"])
            self.assertEqual(code, evlock.EXIT_FINDINGS, output)
            self.assertIn(f"function-length {SOURCE}:1: sample_sum: body lines 21, limit 20", output)

    def test_a_test_file_has_its_own_limits_and_only_those(self):
        with limits_tree([place(TEST, "test_statements_31.c")]) as built:
            self.assertEqual([finding.detail for finding in check(built)[0]],
                             ["t_sum_counts_up: statements 31, limit 30"])

    def test_a_long_suite_is_a_long_main(self):
        with limits_tree([("write", TEST, suite_text(31))]) as built:
            self.assertEqual([finding.detail for finding in check(built)[0]], ["main: body lines 31, limit 30"])

    def test_a_parameter_name_is_fixed_only_in_its_place_in_another_modules_header(self):
        with limits_tree([place(SOURCE, "fixed_parameter_moved.c")]) as built:
            self.assertEqual(sorted(finding.detail for finding in check(built)[0]),
                             ["parameter 'id' of ev_apply", "parameter 'ok' of ev_apply"])

    def test_every_short_name_role_is_named(self):
        roles = {"short_parameter.c": "parameter 'by' of sample_scale", "short_local.c": "local 'ab'",
                 "short_field.c": "field 'xy'", "short_function.c": "function 'fn'", "short_type.c": "type 'st'",
                 "short_tag.c": "tag 'pt'", "short_enum_constant.c": "enum constant 'ON'", "short_label.c": "label 'ok'"}
        for name, detail in roles.items():
            with self.subTest(case=name), limits_tree([place(SOURCE, name)]) as built:
                self.assertEqual([finding.detail for finding in check(built)[0]], [detail])

    def test_every_preprocessor_line_but_include_and_the_guard_is_a_macro(self):
        with limits_tree([place(SOURCE, "guard_in_source.c")]) as built:
            self.assertEqual([finding.where for finding in check(built)[0]],
                             [f"{SOURCE}:1", f"{SOURCE}:2", f"{SOURCE}:8"])
        with limits_tree([place(HEADER, "second_define.h")]) as built:
            self.assertEqual([(finding.where, finding.detail) for finding in check(built)[0]],
                             [(f"{HEADER}:6", "#define of the macro SAMPLE_CASE_WIDTH, which is not the include guard")])

    def test_a_prefix_matches_whole_path_parts(self):
        self.assertTrue(evlimits.under("lib/rt/ev/src/ev.c", "lib/rt/ev"))
        self.assertTrue(evlimits.under("lib/rt/ev", "lib/rt/ev"))
        self.assertFalse(evlimits.under("lib/rt/evcat/src/evcat.c", "lib/rt/ev"))
        self.assertFalse(evlimits.under("lib/rt/evx.c", "lib/rt/ev"))
        scope = evlimits.Scope(["lib/rt/evcat"], ["lib/rt/ev"], [])
        self.assertEqual(evlimits.place_of("lib/rt/evcat/evcat.h", scope), "checked")
        self.assertEqual(evlimits.place_of("lib/rt/ev/ev.h", scope), "exempt")
        self.assertIsNone(evlimits.place_of("lib/rt/evx/evx.h", scope))

    def test_the_longer_of_a_checked_and_an_exempt_prefix_decides(self):
        scope = evlimits.Scope(["lib/fmt/keyset", "lib/rt", "lib/old/x/y"], ["lib/fmt", "lib/rt/ev", "lib/old"], [])
        self.assertEqual(evlimits.place_of("lib/fmt/keyset/src/keyset.c", scope), "checked")
        self.assertEqual(evlimits.place_of("lib/fmt/jw/jw.h", scope), "exempt")
        self.assertEqual(evlimits.place_of("lib/rt/evcat/evcat.h", scope), "checked")
        self.assertEqual(evlimits.place_of("lib/rt/ev/src/ev.c", scope), "exempt")
        self.assertEqual(evlimits.place_of("lib/old/x/y/z.c", scope), "checked")
        self.assertEqual(evlimits.place_of("lib/old/x/z.c", scope), "exempt")
        inner_checked = edit(SCOPES, CHECKED, 'checked = ["lib/rt/evcat", "lib/mod", "apps", "lib/rt/ev/src"]')
        with limits_tree([inner_checked]) as built:
            self.assertEqual([(finding.name, finding.where) for finding in check(built)[0]],
                             [("comment", "lib/rt/ev/src/ev.c:3"), ("short-name", "lib/rt/ev/src/ev.c:4"),
                              ("short-name", "lib/rt/ev/src/ev.c:4")])
        inner_exempt = edit(SCOPES, EXEMPT, 'exempt = ["lib/rt/ev", "gate", "lib/mod/sample/src"]')
        with limits_tree([inner_exempt, place("lib/mod/sample/src/sample_more.c", "comment_line.c")]) as built:
            self.assertEqual(check(built)[0], [])


class Fragments(unittest.TestCase):

    def look(self, text, path=FRAGMENT):
        with limits_tree([("write", path, text), fragments(path)]) as built:
            code, output = run_main(evlimits.main, ["--root", built.root, "base"])
            return code, output.splitlines()

    def test_a_listed_fragment_of_rows_is_checked_and_passes(self):
        code, lines = self.look(FRAGMENT_ROWS)
        self.assertEqual(code, evlock.EXIT_CLEAN, lines)
        self.assertIn("1 of 1 listed fragments checked", lines[-1])
        self.assertIn("evlimits: 5 files under checked paths (1 in tests/) with 4 function definitions checked", lines[-1])

    def test_a_listed_fragment_is_held_to_the_rules_for_text(self):
        row = "    &demo_system,\n"
        wide = '    {.name = "%s", .order = 15},\n'
        cases = [("a // comment", "comment", row + "    // more\n", 6), ("a /* */ comment", "comment", row + "    /* more */\n", 6),
                 ("a macro", "macro", "#define DEMO_ROW 15\n" + row, 5), ("a macro with arguments", "macro", "#define DEMO_ROW(one) one\n" + row, 5),
                 ("a condition", "macro", "#if 1\n" + row, 5), ("a pragma", "macro", "#pragma once\n" + row, 5),
                 ("a ctest macro", "macro", "    CTEST_SUITE(demo_system),\n" + row, 5),
                 ("a line of 161 bytes", "line-length", wide % ("w" * 131) + row, 5)]
        self.assertEqual(len(wide % ("w" * 131)) - 1, 161)
        for name, finding, rows, line in cases:
            with self.subTest(name):
                code, lines = self.look(FRAGMENT_ROWS.replace(row, rows))
                self.assertEqual(code, evlock.EXIT_FINDINGS, lines)
                self.assertTrue(lines[0].startswith(f"{finding} {FRAGMENT}:{line}: "), lines)
        self.assertEqual(self.look(FRAGMENT_ROWS.replace(row, wide % ("w" * 130) + row))[0], evlock.EXIT_CLEAN)
        code, lines = self.look(FRAGMENT_ROWS.replace(row, row * 495))
        self.assertEqual((code, lines[0]), (evlock.EXIT_FINDINGS, f"file-length {FRAGMENT}: 501 lines, limit 500"))
        self.assertEqual(self.look(FRAGMENT_ROWS.replace(row, row * 494))[0], evlock.EXIT_CLEAN)

    def test_a_listed_header_that_is_c_on_its_own_is_held_to_every_rule(self):
        for finding, name in (("short-name", "short_parameter.c"), ("function-length", "body_21_lines.c")):
            with self.subTest(name):
                code, lines = self.look(case(name))
                self.assertEqual(code, evlock.EXIT_FINDINGS, lines)
                self.assertTrue(lines[0].startswith(f"{finding} {FRAGMENT}:"), lines)

    def test_what_is_neither_c_nor_rows_stops_the_tool(self):
        row = "    &demo_system,\n"
        for line in ("    &other_system,\n    int id;", "    {.name = \"more\",", "    }, {", "    },", "    {(15]},", "    (enum { ON }){0},",
                     "    (enum __attribute__((packed)) { ON, NO }){0},", "    (enum mode : int { ON, NO }){0},", "    (struct pt { int }){0},",
                     "    {1}, int fx(int by) { while (by) { } }", "    {1}, int fx(int by) { }", "    {1}, int (fx)(int by) { }",
                     "    {1}, int fx(void) __attribute__((cold)) { }", "    {1}, int fx(void) [[cold]] { }", "    {1} {2},",
                     "    [[nodiscard]] static int fx(int by) { while (by) { } }",
                     "    sizeof(struct pt { int }),",
                     "    ({ demo(); }),"):
            with self.subTest(line):
                code, lines = self.look(FRAGMENT_ROWS.replace(row, line + "\n"))
                self.assertEqual(code, evlock.EXIT_ERROR, lines)
                self.assertTrue(lines[0].startswith(f"evlimits: error: {FRAGMENT}:"), lines)

    def test_the_values_of_rows_pass(self):
        rows = ("    {.pair = {1, 2}, .more = &(struct demo_pair){3, 4}, .many = (int[]){5, 6}},\n"
                "    [DEMO_ROW] = {.size = sizeof(struct demo_pair) + sizeof (int[2]){7, 8}, .run = (demo_run *)demo_start},\n"
                "    (demo_pair){9, 10}, {demo_call(11), {{12}}},\n")
        code, lines = self.look(FRAGMENT_ROWS.replace("    &demo_system,\n", rows))
        self.assertEqual(code, evlock.EXIT_CLEAN, lines)

    def test_a_listed_fragment_is_checked_under_whatever_path_it_lies(self):
        noted = FRAGMENT_ROWS.replace("    &demo_system,", "    &demo_system, // more")
        code, lines = self.look(noted, "lib/rt/ev/ev_rows_more.h")
        self.assertEqual((code, len(lines)), (evlock.EXIT_FINDINGS, 2), lines)
        self.assertTrue(lines[0].startswith("comment lib/rt/ev/ev_rows_more.h:5: "), lines)
        code, lines = self.look(FRAGMENT_ROWS, "lib/newtier/rows_more.h")
        self.assertEqual((code, len(lines)), (evlock.EXIT_FINDINGS, 2), lines)
        self.assertTrue(lines[0].startswith("file-without-limits-scope lib/newtier/rows_more.h: "), lines)

    def test_an_unlisted_header_of_rows_cannot_be_parsed(self):
        with limits_tree([("write", FRAGMENT, FRAGMENT_ROWS)]) as built:
            code, output = run_main(evlimits.main, ["--root", built.root, "base"])
            self.assertEqual(code, evlock.EXIT_ERROR, output)
            self.assertIn(f"evlimits: error: {FRAGMENT}:4: cannot parse", output)

    def test_a_listed_fragment_that_is_not_in_the_tree_is_a_finding(self):
        with limits_tree([fragments(FRAGMENT)]) as built:
            findings, _ = check(built)
            self.assertEqual(names(findings), {"fragment-without-file"}, findings)
            self.assertEqual(run_main(evlimits.main, ["--root", built.root, "base"])[0], evlock.EXIT_FINDINGS)

    def test_a_listed_fragment_beside_an_unlisted_one_still_fails_the_unlisted(self):
        other = "apps/demo/app/demo_rows_other.h"
        edits = [("write", FRAGMENT, FRAGMENT_ROWS), ("write", other, FRAGMENT_ROWS), fragments(FRAGMENT)]
        with limits_tree(edits) as built:
            code, output = run_main(evlimits.main, ["--root", built.root, "base"])
            self.assertEqual(code, evlock.EXIT_ERROR, output)
            self.assertIn(f"evlimits: error: {other}:4: cannot parse", output)


class Allowed(unittest.TestCase):

    def run_case(self, edits):
        with limits_tree(edits) as built:
            code, output = run_main(evlimits.main, ["--root", built.root, "base"])
            return code, output, check(built)[0]

    def test_an_allowed_value_holds_and_the_count_in_use_is_printed(self):
        code, output, findings = self.run_case([place(SOURCE, "parameters_5.c"),
                                                allow(file=SOURCE, function="sample_mix", measure="parameter-count",
                                                      allowed=5)])
        self.assertEqual((code, findings), (evlock.EXIT_CLEAN, []), output)
        self.assertIn("1 of 1 allow entries in use; 0 findings", output)

    def test_a_value_above_the_allowed_one_is_a_finding_naming_it(self):
        code, output, findings = self.run_case([place(SOURCE, "parameters_5.c"),
                                                allow(file=SOURCE, function="sample_mix", measure="statement-count",
                                                      allowed=25)])
        self.assertEqual([finding.name for finding in findings], ["parameter-count", "allow-stale"], output)
        code, output, findings = self.run_case([place(TEST, "test_statements_31.c"),
                                                allow(file=TEST, function="t_sum_counts_up",
                                                      measure="statement-count", allowed=31)])
        self.assertEqual(findings, [], output)
        longer = case("test_statements_31.c").replace("total += 1;", "total += 1; total += 0;", 1)
        with limits_tree([("write", TEST, longer),
                          allow(file=TEST, function="t_sum_counts_up", measure="statement-count", allowed=31)]) as built:
            self.assertEqual([finding.detail for finding in check(built)[0]],
                             ["t_sum_counts_up: statements 32, limit 31"])

    def test_an_entry_nothing_needs_is_stale(self):
        stale = [[allow(file=SOURCE, function="sample_mix", measure="parameter-count", allowed=5)],
                 [place(SOURCE, "parameters_4.c"),
                  allow(file=SOURCE, function="sample_mix", measure="parameter-count", allowed=5)],
                 [place(SOURCE, "parameters_5.c"),
                  allow(file=SOURCE, function="sample_other", measure="parameter-count", allowed=5)],
                 [place("lib/rt/ev/src/ev_more.c", "parameters_5.c"),
                  allow(file="lib/rt/ev/src/ev_more.c", function="sample_mix", measure="parameter-count", allowed=5)]]
        for position, edits in enumerate(stale):
            with self.subTest(case=position):
                code, output, findings = self.run_case(edits)
                self.assertEqual(code, evlock.EXIT_FINDINGS, output)
                self.assertIn("allow-stale", {finding.name for finding in findings})
                self.assertIn("0 of 1 allow entries in use", output)


class Measures(unittest.TestCase):

    def test_braces_and_slashes_inside_literals_and_a_continued_include_do_not_fool_the_lexer(self):
        lexed = evlimits.Lexer(case("tricky_lexing.c"), "tricky_lexing.c").run()
        self.assertEqual(lexed.comments, [])
        self.assertEqual([(directive.line, directive.name) for directive in lexed.directives], [(1, "include")])
        functions = measured("tricky_lexing.c")
        self.assertEqual(functions["sample_brace"], evlimits.Function("sample_brace", 6, 1, 6, 3, 1, 3))
        self.assertEqual(functions["sample_after"], evlimits.Function("sample_after", 13, 0, 3, 1, 0, 1))

    def test_a_prefixed_literal_is_one_token_and_a_digraph_is_its_mark(self):
        lexed = evlimits.Lexer("u8\"a b\" L'\\'' u8c U\"\" <% a<:1.5e+3:> <<= - -> %>", "x.c").run()
        self.assertEqual([(token.kind, token.text) for token in lexed.tokens],
                         [("string", 'u8"a b"'), ("char", "L'\\''"), ("name", "u8c"), ("string", 'U""'), ("punct", "{"),
                          ("name", "a"), ("punct", "["), ("number", "1.5e+3"), ("punct", "]"), ("punct", "<<="),
                          ("punct", "-"), ("punct", "->"), ("punct", "}")])

    def test_an_else_if_chain_stays_flat(self):
        self.assertEqual(measured("else_if_chain.c")["sample_bucket"],
                         evlimits.Function("sample_bucket", 1, 1, 11, 7, 1, 4))

    def test_and_or_and_conditional_operators_are_decisions(self):
        self.assertEqual(measured("decisions.c")["sample_decide"],
                         evlimits.Function("sample_decide", 1, 2, 5, 3, 0, 5))

    def test_a_case_in_a_nested_switch_counts_once_at_its_own_depth(self):
        self.assertEqual(measured("nested_switch.c")["sample_route"],
                         evlimits.Function("sample_route", 1, 2, 15, 11, 2, 4))

    def test_a_bare_block_is_one_level_deeper(self):
        self.assertEqual(measured("nesting_4.c")["sample_depth"].nesting, 4)
        self.assertEqual(measured("nesting_3.c")["sample_depth"].nesting, 3)

    def test_a_ctest_macro_adds_what_its_expansion_adds(self):
        with limits_tree() as built:
            macros = evlimits.ctest_macros(built.root)
        self.assertEqual(sorted(macros), ["CHECK", "CHECK_EQ_U64", "CTEST_SUITE"])
        functions = measured("ctest_used_in_test.c", macros)
        self.assertEqual(functions["t_one_is_one"].cyclomatic, 2)
        self.assertEqual(functions["main"], evlimits.Function("main", 8, 2, 5, 2, 0, 1))

    def test_a_variadic_function_counts_its_dots_as_a_parameter(self):
        lexed = evlimits.Lexer("int sample_print(const char *format, ...) {\n    return 0;\n}\n", "x.c").run()
        self.assertEqual(evlimits.Parser(lexed.tokens, "x.c", {}).unit().functions[0].params, 2)


class ManyFiles(unittest.TestCase):
    """More files than the worker processes take at once: the result is that of one file checked after the other."""

    FILES = evlimits.WORKERS * evlimits.FILES_AT_ONCE + 9

    def source(self, index):
        return f"lib/mod/sample/src/many_{index:03}.c"

    def many(self, **others):
        """FILES sources; every seventh has a comment, so findings come from every worker."""
        named = {int(key[1:]): name for key, name in others.items()}
        return [place(self.source(index), named.get(index, "clean_source.c" if index % 7 else "comment_line.c"))
                for index in range(self.FILES)]

    def test_the_findings_come_in_the_order_of_the_files(self):
        with limits_tree(self.many(f3="parameters_5.c", f100="body_21_lines.c")) as built:
            findings, summary = check(built)
            context = evlimits.Context(built.root, evlimits.ctest_macros(built.root), evlimits.Allows([]))
            one_by_one = [finding for path in evlimits.tree_files(built.root) if path.startswith("lib/mod/")
                          for finding in context.check(path).findings]
        self.assertEqual(findings, one_by_one)
        self.assertEqual(len({finding.where for finding in findings}), 2 + len(range(0, self.FILES, 7)))
        self.assertIn(f"evlimits: {self.FILES + 5} files under checked paths (1 in tests/)", summary)

    def test_the_first_file_that_cannot_be_parsed_is_named(self):
        broken = self.many(f40="unbalanced_brace.c", f39="stray_character.c", f130="splice_outside_directive.c")
        with limits_tree(broken) as built:
            code, output = run_main(evlimits.main, ["--root", built.root, "base"])
        self.assertEqual(code, evlock.EXIT_ERROR, output)
        self.assertEqual(output.count("cannot parse"), 1, output)
        self.assertIn(f"evlimits: error: {self.source(39)}:2: cannot parse", output)

    def test_an_allow_entry_used_in_one_worker_is_in_use(self):
        entries = [allow(file=self.source(120), function="sample_mix", measure="parameter-count", allowed=5)]
        with limits_tree(self.many(f120="parameters_5.c") + entries) as built:
            findings, summary = check(built)
        self.assertEqual(names(findings), {"comment"})
        self.assertIn("1 of 1 allow entries in use", summary)

    def test_a_worker_that_dies_is_an_error(self):
        def die(context, path):
            os._exit(0)
        with limits_tree() as built, unittest.mock.patch.object(evlimits.Context, "check", die):
            code, output = run_main(evlimits.main, ["--root", built.root, "base"])
        self.assertEqual(code, evlock.EXIT_ERROR, output)
        self.assertIn("evlimits: error: a worker process ended", output)


    def test_no_worker_outlives_a_killed_run(self):
        slow = ("import os, sys, time, evlimits\n"
                "def wait(context, path):\n    os.write(1, b'w')\n    time.sleep(60)\n"
                "evlimits.Context.check = wait\nevlimits.run(sys.argv[1], 'base')\n")
        tools = os.path.dirname(os.path.abspath(evlimits.__file__))
        with limits_tree(self.many()) as built, subprocess.Popen(
                [sys.executable, "-B", "-c", slow, built.root], cwd=tools, stdout=subprocess.PIPE) as started:
            self.assertEqual(started.stdout.read(evlimits.WORKERS), b"w" * evlimits.WORKERS)
            started.kill()
            ended = select.select([started.stdout], [], [], 20)[0]
            self.assertEqual((ended, ended and started.stdout.read()), ([started.stdout], b""))


class FailsClosed(unittest.TestCase):

    def test_a_file_it_cannot_parse_is_an_error_naming_file_and_line(self):
        for name, line in UNPARSABLE:
            with self.subTest(case=name), limits_tree([place(SOURCE, name)]) as built:
                code, output = run_main(evlimits.main, ["--root", built.root, "base"])
                self.assertEqual(code, evlock.EXIT_ERROR, output)
                self.assertIn(f"evlimits: error: {SOURCE}:{line}: cannot parse", output)

    def test_inputs_it_cannot_read_or_understand_are_errors(self):
        for position, edits in enumerate(INPUT_ERRORS):
            with self.subTest(case=position), limits_tree(edits) as built:
                code, output = run_main(evlimits.main, ["--root", built.root, "base"])
                self.assertEqual(code, evlock.EXIT_ERROR, output)
                self.assertIn("evlimits: error:", output)

    def test_a_bad_base_revision_or_a_tree_outside_git_is_an_error(self):
        with limits_tree() as built:
            self.assertEqual(run_main(evlimits.main, ["--root", built.root, "no-such-revision"])[0], evlock.EXIT_ERROR)
        with tempfile.TemporaryDirectory(prefix="t522b-") as scratch:
            built = Tree(scratch, os.path.join("limits", "tree"))
            self.assertEqual(run_main(evlimits.main, ["--root", built.root, "base"])[0], evlock.EXIT_ERROR)

    def test_a_missing_base_revision_is_a_usage_error(self):
        with open(os.devnull, "w", encoding="utf-8") as sink, contextlib.redirect_stderr(sink):
            with self.assertRaises(SystemExit) as raised:
                evlimits.main(["--root", "."])
        self.assertEqual(raised.exception.code, 2)


if __name__ == "__main__":
    unittest.main()
