#include "ctest/ctest.h"
#include "lib/fmt/includes/tests/includes_kit.h"

static const char *show(const char *text) {
    return includes_kit_show(core_str_from_cstr(text), INCLUDES_ROWS);
}

static void t_a_macro_include_is_reported(ctest_t *test) {
    CHECK_EQ_STR(test, show("#include NAME\n"), "U1 ");
    CHECK_EQ_STR(test, show("#include NAME(\"a.h\")\n"), "U1 ");
    CHECK_EQ_STR(test, show("#include\n#include \"a.h\"\n"), "U1 , Q2 a.h");
}

static void t_a_name_that_is_not_whole_is_reported(ctest_t *test) {
    CHECK_EQ_STR(test, show("#include \"a.h\n"), "U1 ");
    CHECK_EQ_STR(test, show("#include \"a\\\nb.h\"\n"), "U1 ");
    CHECK_EQ_STR(test, show("#include \"\"\n"), "U1 ");
    CHECK_EQ_STR(test, show("#include <a.h"), "U1 ");
    CHECK_EQ_STR(test, show("#include \""), "U1 ");
}

static void t_other_ways_to_include(ctest_t *test) {
    CHECK_EQ_STR(test, show("#include_next <a.h>\n"), "U1 include_next");
    CHECK_EQ_STR(test, show("#import \"a.h\"\n"), "U1 import");
    CHECK_EQ_STR(test, show("#embed \"a.bin\"\n"), "E1 embed");
}

static void t_a_question_for_a_file(ctest_t *test) {
    CHECK_EQ_STR(test, show("#if __has_include(\"a.h\")\n"), "S1 __has_include");
    CHECK_EQ_STR(test, show("#ifdef __has_include_next\n"), "S1 __has_include_next");
    CHECK_EQ_STR(test, show("#if __has_embed(<a>)\n"), "S1 __has_embed");
}

static void t_the_assembler_reads_files_too(ctest_t *test) {
    CHECK_EQ_STR(test, show("\n__asm__(\"." "incbin \\\"a\\\"\");\n"), "B2 ." "incbin");
    CHECK_EQ_STR(test, show("\n__asm__(\"a\\n." "include \\\"a\\\"\");\n"), "B2 ." "include");
}

static void t_the_clock_is_reported(ctest_t *test) {
    CHECK_EQ_STR(test, show("char *a = __DATE__ __TIME__;\n__TIMESTAMP__"), "C1 __DATE__, C1 __TIME__, C2 __TIMESTAMP__");
    CHECK_EQ_STR(test, show("#define NOW __DATE__\n"), "C1 __DATE__");
    CHECK_EQ_STR(test, show("x = L\"a\" __TIME__;"), "C1 __TIME__");
    CHECK_EQ_STR(test, show("#include __DATE__\n"), "U1 , C1 __DATE__");
}

static void t_a_word_over_two_lines(ctest_t *test) {
    CHECK_EQ_STR(test, show("__DA\\\nTE__"), "C1 __DA\\\nTE__");
    CHECK_EQ_STR(test, show("\\\n__DATE__\\\n;"), "C2 __DATE__");
    CHECK_EQ_STR(test, show("\".\\\nincbin\""), "B1 .\\\nincbin");
}

static void t_what_only_looks_like_it(ctest_t *test) {
    CHECK_EQ_STR(test, show("x__DATE__ __DATE__x 1__DATE__ \"__DATE__\" // __DATE__\n"), "");
    CHECK_EQ_STR(test, show("\"." "incbinx\" \"incbin\" \".inc\" \"bin\""), "");
}

CTEST_SUITE("includes_unsafe",
            {"a_macro_include_is_reported", t_a_macro_include_is_reported},
            {"a_name_that_is_not_whole_is_reported", t_a_name_that_is_not_whole_is_reported},
            {"other_ways_to_include", t_other_ways_to_include},
            {"a_question_for_a_file", t_a_question_for_a_file},
            {"the_assembler_reads_files_too", t_the_assembler_reads_files_too},
            {"the_clock_is_reported", t_the_clock_is_reported},
            {"a_word_over_two_lines", t_a_word_over_two_lines},
            {"what_only_looks_like_it", t_what_only_looks_like_it})
