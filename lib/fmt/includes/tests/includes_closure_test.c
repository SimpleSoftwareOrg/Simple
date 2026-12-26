#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/includes/tests/includes_kit.h"

enum { CHAIN_TEXT = 64, WIDE_ROWS = INCLUDES_ROWS + 1, WIDE_NAME = 1024, WIDE_TEXT = INCLUDES_NAME_BYTES * 2 };

static const includes_kit_file g_tree[] = {
    {"lib/a/a.c", "#include \"lib/a/a.h\"\n#include \"part.h\"\n#include <stdint.h>\n"},
    {"lib/a/a.h", "#include \"lib/b/b.h\"\n#include <stdint.h>\n"},
    {"lib/a/part.h", "#include \"lib/a/a.h\"\n#include \"made.h\"\n"},
    {"lib/b/b.h", "#include \"lib/a/a.h\"\nint now = __TIME__;\n#include NAME\n"},
    {"one.h", "#include \"one.h\"\n"},
    {"far.c", "#include \"../x.h\"\n"},
    {NULL, NULL},
};

static const char g_whole[] =
    "0 lib/a/a.c from 0:0\n1 lib/a/a.h from 0:1\n2 lib/a/part.h from 0:2\n"
    "3 stdint.h from 0:3 away\n4 lib/b/b.h from 1:1 C2\n5 made.h from 2:2 away\n";

static includes_needs g_needs;
static char g_wide[WIDE_TEXT];

static void t_each_file_stands_once(ctest_t *test) {
    includes_port port = includes_kit_port(g_tree);
    CHECK_EQ_STR(test, includes_kit_closure(&port, "lib/a/a.c"), g_whole);
}

static void t_a_file_that_includes_itself(ctest_t *test) {
    includes_port port = includes_kit_port(g_tree);
    CHECK_EQ_STR(test, includes_kit_closure(&port, "one.h"), "0 one.h from 0:0\n");
}

static void t_a_name_outside_is_kept_as_written(ctest_t *test) {
    includes_port port = includes_kit_port(g_tree);
    CHECK_EQ_STR(test, includes_kit_closure(&port, "far.c"), "0 far.c from 0:0\n1 ../x.h from 0:1 away\n");
}

static bool has_all(void *context, core_str_t path) {
    (void)context;
    return path.len != 0;
}

static void t_a_file_that_is_not_there(ctest_t *test) {
    static const includes_kit_file files[] = {{"a.c", "#include \"x.h\"\n"}, {NULL, NULL}};
    includes_port port = includes_kit_port(files);
    includes_answer answer = includes_closure(&port, core_str_from_cstr("none.c"), &g_needs);
    CHECK_EQ_U64(test, answer.code, INCLUDES_GONE);
    CHECK_EQ_U64(test, answer.count, 0);
    port.has = has_all;
    answer = includes_closure(&port, core_str_from_cstr("a.c"), &g_needs);
    CHECK_EQ_U64(test, answer.code, INCLUDES_GONE);
    CHECK_EQ_U64(test, answer.count, 1);
}

static bool chain_read(void *context, core_str_t path, core_str_t *text) {
    static char bytes[CHAIN_TEXT];
    const uint32_t *last = context;
    uint32_t number = 0;
    for (size_t index = 1; index < path.len; index++) number = number * 10u + (uint8_t)path.ptr[index] - '0';
    (void)snprintf(bytes, sizeof bytes, "#include \"h%u\"\n", number + 1u);
    *text = (core_str_t){bytes, number < *last ? strlen(bytes) : 0u};
    return true;
}

static void t_four_thousand_and_ninety_six_files(ctest_t *test) {
    uint32_t last = INCLUDES_FILES - 1;
    includes_port port = includes_kit_port(g_tree);
    includes_answer answer;
    port.context = &last;
    port.has = has_all;
    port.read = chain_read;
    answer = includes_closure(&port, core_str_from_cstr("h0"), &g_needs);
    CHECK_EQ_U64(test, answer.code, INCLUDES_READ);
    CHECK_EQ_U64(test, answer.count, INCLUDES_FILES);
    last++;
    answer = includes_closure(&port, core_str_from_cstr("h0"), &g_needs);
    CHECK_EQ_U64(test, answer.code, INCLUDES_FULL);
    CHECK_EQ_U64(test, answer.count, INCLUDES_FILES - 1);
}

static bool wide_read(void *context, core_str_t path, core_str_t *text) {
    const core_str_t *whole = context;
    (void)path;
    *text = *whole;
    return true;
}

static bool has_none(void *context, core_str_t path) {
    (void)context;
    return path.len == 0;
}

static size_t wide_put(size_t used, uint32_t number, uint32_t length) {
    int count = snprintf(g_wide + used, sizeof g_wide - used, "#include <%0*u>\n", (int)length, number);
    return used + (count > 0 ? (size_t)count : 0u);
}

static void t_a_file_with_too_many_rows(ctest_t *test) {
    core_str_t text = {g_wide, 0};
    includes_port port = {.context = &text, .has = has_none, .read = wide_read};
    includes_answer answer;
    for (uint32_t index = 0; index < INCLUDES_ROWS; index++) text.len = wide_put(text.len, index, 1);
    answer = includes_closure(&port, core_str_from_cstr("a.c"), &g_needs);
    CHECK_EQ_U64(test, answer.code, INCLUDES_READ);
    CHECK_EQ_U64(test, answer.count, WIDE_ROWS);
    text.len = wide_put(text.len, INCLUDES_ROWS, 1);
    answer = includes_closure(&port, core_str_from_cstr("a.c"), &g_needs);
    CHECK_EQ_U64(test, answer.code, INCLUDES_FULL);
    CHECK_EQ_U64(test, answer.count, 0);
}

static void t_the_names_have_a_limit(ctest_t *test) {
    core_str_t text = {g_wide, 0};
    includes_port port = {.context = &text, .has = has_none, .read = wide_read};
    includes_answer answer;
    for (uint32_t index = 0; index < INCLUDES_NAME_BYTES / WIDE_NAME - 1u; index++) text.len = wide_put(text.len, index, WIDE_NAME);
    text.len = wide_put(text.len, 0, WIDE_NAME - 3);
    answer = includes_closure(&port, core_str_from_cstr("a.c"), &g_needs);
    CHECK_EQ_U64(test, answer.code, INCLUDES_READ);
    CHECK_EQ_U64(test, g_needs.name_bytes, INCLUDES_NAME_BYTES);
    answer = includes_closure(&port, core_str_from_cstr("aa.c"), &g_needs);
    CHECK_EQ_U64(test, answer.code, INCLUDES_FULL);
    CHECK_EQ_U64(test, answer.count, 0);
}

static void t_the_same_name_there_and_away(ctest_t *test) {
    static const core_str_t roots[] = {{"gate", 4}};
    static const includes_kit_file files[] = {{"a.c", "#include \"c.h\"\n#include <c.h>\n"}, {"c.h", ""}, {NULL, NULL}};
    includes_port port = includes_kit_port(files);
    port.roots = roots;
    port.root_count = 1;
    CHECK_EQ_STR(test, includes_kit_closure(&port, "a.c"), "0 a.c from 0:0\n1 c.h from 0:1\n2 c.h from 0:2 away\n");
}

static void t_a_second_question_begins_anew(ctest_t *test) {
    includes_port port = includes_kit_port(g_tree);
    CHECK_EQ_STR(test, includes_kit_closure(&port, "lib/a/a.c"), g_whole);
    CHECK_EQ_STR(test, includes_kit_closure(&port, "one.h"), "0 one.h from 0:0\n");
    CHECK_EQ_STR(test, includes_kit_closure(&port, "lib/a/a.c"), g_whole);
}

CTEST_SUITE("includes_closure",
            {"each_file_stands_once", t_each_file_stands_once},
            {"a_file_that_includes_itself", t_a_file_that_includes_itself},
            {"a_name_outside_is_kept_as_written", t_a_name_outside_is_kept_as_written},
            {"a_file_that_is_not_there", t_a_file_that_is_not_there},
            {"four_thousand_and_ninety_six_files", t_four_thousand_and_ninety_six_files},
            {"a_file_with_too_many_rows", t_a_file_with_too_many_rows},
            {"the_names_have_a_limit", t_the_names_have_a_limit},
            {"the_same_name_there_and_away", t_the_same_name_there_and_away},
            {"a_second_question_begins_anew", t_a_second_question_begins_anew})
