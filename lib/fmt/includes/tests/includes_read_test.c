#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/fmt/includes/tests/includes_kit.h"

static const char *show(const char *text) {
    return includes_kit_show(core_str_from_cstr(text), INCLUDES_ROWS);
}

static void t_both_branches_of_an_if_count(ctest_t *test) {
    CHECK_EQ_STR(test, show("#if A\n#include \"a.h\"\n#else\n#include <b.h>\n#endif\n"), "Q2 a.h, A4 b.h");
    CHECK_EQ_STR(test, show("#if 0\n#include \"a.h\"\n#endif\n"), "Q2 a.h");
}

static void t_an_include_in_a_comment_does_not(ctest_t *test) {
    CHECK_EQ_STR(test, show("/* #include \"a.h\" */\n// #include \"b.h\"\n/*\n#include \"c.h\"\n*/ #include \"d.h\"\n"), "Q5 d.h");
    CHECK_EQ_STR(test, show("/*/ #include \"a.h\" */\n"), "");
    CHECK_EQ_STR(test, show("/* a * / **/#include \"a.h\"\n"), "Q1 a.h");
    CHECK_EQ_STR(test, show("#include \"a.h\" /* open\n#include \"b.h\"\n"), "Q1 a.h");
}

static void t_an_include_in_a_string_does_not(ctest_t *test) {
    CHECK_EQ_STR(test, show("char *a = \"\\\n#include \\\"x.h\\\"\";\n#include \"a.h\"\n"), "Q3 a.h");
}

static void t_quotes_end_where_they_end(ctest_t *test) {
    CHECK_EQ_STR(test, show("char a = '\"';\n#include \"a.h\"\n"), "Q2 a.h");
    CHECK_EQ_STR(test, show("char a = '\\'';\n#include \"a.h\"\n"), "Q2 a.h");
    CHECK_EQ_STR(test, show("char *a = \"\\\\\" \"\\\"\"; /*\n#include \"x.h\"\n*/\n#include \"a.h\"\n"), "Q4 a.h");
    CHECK_EQ_STR(test, show("#error don't /* x\n#include \"a.h\"\n"), "Q2 a.h");
    CHECK_EQ_STR(test, show("#error don't \\"), "");
}

static void t_a_comment_may_stand_between(ctest_t *test) {
    CHECK_EQ_STR(test, show("int a; /*\n*/ #include \"a.h\"\n"), "");
    CHECK_EQ_STR(test, show("#/* a */include/* b\n */\"a.h\"\n#include \"b.h\"\n"), "Q1 a.h, Q3 b.h");
}

static void t_joined_lines_are_one(ctest_t *test) {
    CHECK_EQ_STR(test, show("#inc\\\nlude \\\n  \"a.h\"\n#include \"b.h\"\n"), "Q1 a.h, Q4 b.h");
    CHECK_EQ_STR(test, show("// x \\\n#include \"a.h\"\n#include \"b.h\"\n"), "Q3 b.h");
    CHECK_EQ_STR(test, show("/\\\n/ #include \"a.h\"\n/\\\n* x *\\\n/ #include \"b.h\"\n"), "Q5 b.h");
    CHECK_EQ_STR(test, show("#include \"a.h\"\\\r\n\r\n#include \"b.h\"\r\n"), "Q1 a.h, Q3 b.h");
}

static void t_the_line_begins_with_it(ctest_t *test) {
    CHECK_EQ_STR(test, show("int a; #include \"a.h\"\n"), "");
    CHECK_EQ_STR(test, show(" \t# include<a.h>\n"), "A1 a.h");
    CHECK_EQ_STR(test, show("\v\f#\v\finclude <a.h>\n"), "A1 a.h");
    CHECK_EQ_STR(test, show("%:include <a.h>\n"), "A1 a.h");
    CHECK_EQ_STR(test, show("#includes \"a.h\"\n#define include \"b.h\"\n"), "");
    CHECK_EQ_STR(test, show("#define A #include \"a.h\"\n"), "");
}

static void t_a_mark_at_the_start_is_passed_over(ctest_t *test) {
    CHECK_EQ_STR(test, show("\xEF\xBB\xBF#include \"a.h\"\n#include \"b.h\"\n"), "Q1 a.h, Q2 b.h");
    CHECK_EQ_STR(test, show("\xEF\xBB\xBF"), "");
    CHECK_EQ_STR(test, show("\xEF\xBB #include \"a.h\"\n#include \"b.h\"\n"), "Q2 b.h");
    CHECK_EQ_STR(test, show("\n\xEF\xBB\xBF#include \"a.h\"\n"), "");
}

static void t_a_return_alone_ends_a_line(ctest_t *test) {
    CHECK_EQ_STR(test, show("// x\r#include \"a.h\"\r"), "Q2 a.h");
    CHECK_EQ_STR(test, show("int a;\r#include \"a.h\"\rint b;\n#include \"b.h\"\n"), "Q2 a.h, Q4 b.h");
    CHECK_EQ_STR(test, show("#error don't /* x\r#include \"a.h\"\r\r\n#include \"b.h\"\n"), "Q2 a.h, Q4 b.h");
    CHECK_EQ_STR(test, show("#include \"a.h\r\"\n#\rinclude <b.h>\n"), "U1 ");
    CHECK_EQ_STR(test, show("#inc\\\rlude \"a.h\"\r// x \\\r#include \"b.h\"\r#include \"c.h\""), "Q1 a.h, Q5 c.h");
}

static void t_blanks_may_stand_before_the_line_end(ctest_t *test) {
    CHECK_EQ_STR(test, show("char *s = \"x \\ \n /* \";\n#include \"a.h\"\n"), "Q3 a.h");
    CHECK_EQ_STR(test, show("#incl\\ \nude \"a.h\"\n#incl\\\t\v\f\r\nude \"b.h\"\n"), "Q1 a.h, Q3 b.h");
    CHECK_EQ_STR(test, show("char *s = \"\\ x\"; // \\ x\n#include \"a.h\"\n"), "Q2 a.h");
    CHECK_EQ_STR(test, show("#include \"a\\ \nb.h\"\n"), "U1 ");
    CHECK_EQ_STR(test, show("#include \"a.h\"\\ "), "Q1 a.h");
}

static void t_the_end_may_come_anywhere(ctest_t *test) {
    CHECK_EQ_STR(test, show(""), "");
    CHECK_EQ_STR(test, includes_kit_show((core_str_t){NULL, 0}, INCLUDES_ROWS), "");
    CHECK_EQ_STR(test, show("#"), "");
    CHECK_EQ_STR(test, show("#include \"a.h\""), "Q1 a.h");
    CHECK_EQ_STR(test, show("#include <a//b.h> // c\n"), "A1 a//b.h");
}

static void t_limits(ctest_t *test) {
    core_str_t two = core_str_from_cstr("#include \"a.h\"\n#include \"b.h\"\n");
    core_str_t three = core_str_from_cstr("#include \"a.h\"\n#include \"b.h\"\n#include \"c.h\"\n");
    CHECK_EQ_STR(test, includes_kit_show(two, 2), "Q1 a.h, Q2 b.h");
    CHECK_EQ_STR(test, includes_kit_show(three, 2), "full: Q1 a.h, Q2 b.h");
    CHECK_EQ_STR(test, includes_kit_show((core_str_t){"#include \"a.h\"\n", 16}, INCLUDES_ROWS), "zero: ");
    CHECK_EQ_STR(test, includes_kit_show((core_str_t){"x", INCLUDES_BYTES + 1u}, INCLUDES_ROWS), "large: ");
}

static void t_the_largest_text_is_read(ctest_t *test) {
    static char text[INCLUDES_BYTES];
    static const char last[] = {'\n', '#', 'i', 'n', 'c', 'l', 'u', 'd', 'e', '<', 'a', '>'};
    for (size_t index = 0; index < sizeof text; index++) text[index] = ' ';
    for (size_t index = 0; index < sizeof last; index++) text[sizeof text - sizeof last + index] = last[index];
    CHECK_EQ_STR(test, includes_kit_show((core_str_t){text, sizeof text}, INCLUDES_ROWS), "A2 a");
}

CTEST_SUITE("includes_read",
            {"both_branches_of_an_if_count", t_both_branches_of_an_if_count},
            {"an_include_in_a_comment_does_not", t_an_include_in_a_comment_does_not},
            {"an_include_in_a_string_does_not", t_an_include_in_a_string_does_not},
            {"quotes_end_where_they_end", t_quotes_end_where_they_end},
            {"a_comment_may_stand_between", t_a_comment_may_stand_between},
            {"joined_lines_are_one", t_joined_lines_are_one},
            {"the_line_begins_with_it", t_the_line_begins_with_it},
            {"a_mark_at_the_start_is_passed_over", t_a_mark_at_the_start_is_passed_over},
            {"a_return_alone_ends_a_line", t_a_return_alone_ends_a_line},
            {"blanks_may_stand_before_the_line_end", t_blanks_may_stand_before_the_line_end},
            {"the_end_may_come_anywhere", t_the_end_may_come_anywhere},
            {"limits", t_limits},
            {"the_largest_text_is_read", t_the_largest_text_is_read})
