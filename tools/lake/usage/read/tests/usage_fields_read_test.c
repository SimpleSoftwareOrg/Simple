#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/lake/usage/read/usage_read.h"

enum { FIELD_A = 0, FIELD_A_B, FIELD_A_B_C, FIELD_LONG, FIELDS, LINE_BYTES = 2048 };

static const char long_path[] =
    "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa";
static const char *const paths[FIELDS] = {"a", "a.b", "a.b.c", long_path};

static usage_fields_work work;
static usage_field fields[FIELDS];
static char line_text[LINE_BYTES];

static bool reads_bytes(core_str_t line) {
    usage_field_table table = {paths, fields, FIELDS};
    return usage_fields_read(&work, line, &table);
}

static bool reads(const char *text) {
    return reads_bytes(core_str_from_cstr(text));
}

static void check_field(ctest_t *test, uint32_t place, usage_field_kind kind, const char *text) {
    CHECK_EQ_U64(test, fields[place].kind, kind);
    CHECK_EQ_STR(test, fields[place].text, text);
}

static void t_each_kind_of_value_is_told_apart(ctest_t *test) {
    CHECK(test, reads("{\"a\":{\"b\":{\"c\":-1.5e3}}}"));
    check_field(test, FIELD_A, USAGE_FIELD_OBJECT, "");
    check_field(test, FIELD_A_B, USAGE_FIELD_OBJECT, "");
    check_field(test, FIELD_A_B_C, USAGE_FIELD_NUMBER, "-1.5e3");
    CHECK(test, reads(" {\"a\":{\"b\":\"x\\u0041 \"}} "));
    check_field(test, FIELD_A_B, USAGE_FIELD_TEXT, "xA ");
    check_field(test, FIELD_A_B_C, USAGE_FIELD_MISSING, "");
    CHECK(test, reads("{\"a\":{\"b\":null}}"));
    check_field(test, FIELD_A_B, USAGE_FIELD_NULL, "");
    CHECK(test, reads("{\"a\":{\"b\":true}}"));
    check_field(test, FIELD_A_B, USAGE_FIELD_OTHER, "");
    CHECK(test, reads("{\"a\":{\"b\":[1]}}"));
    check_field(test, FIELD_A_B, USAGE_FIELD_OTHER, "");
}

static void t_values_inside_arrays_are_never_read(ctest_t *test) {
    CHECK(test, reads("[{\"a\":1},\"a\",2]"));
    check_field(test, FIELD_A, USAGE_FIELD_MISSING, "");
    CHECK(test, reads("{\"a\":[{\"b\":1,\"a\":{\"b\":2}},{\"b\":{\"c\":3}},4]}"));
    check_field(test, FIELD_A, USAGE_FIELD_OTHER, "");
    check_field(test, FIELD_A_B, USAGE_FIELD_MISSING, "");
    check_field(test, FIELD_A_B_C, USAGE_FIELD_MISSING, "");
}

static void t_only_the_full_path_counts(ctest_t *test) {
    CHECK(test, reads("{\"x\":{\"a\":1,\"b\":2},\"b\":{\"c\":3},\"c\":4}"));
    check_field(test, FIELD_A, USAGE_FIELD_MISSING, "");
    check_field(test, FIELD_A_B, USAGE_FIELD_MISSING, "");
    check_field(test, FIELD_A_B_C, USAGE_FIELD_MISSING, "");
    CHECK(test, reads("{\"x\":[{\"y\":[1]}],\"a\":{\"x\":{\"b\":1},\"b\":2}}"));
    check_field(test, FIELD_A_B, USAGE_FIELD_NUMBER, "2");
}

static void t_a_key_with_a_dot_or_no_name_is_no_path(ctest_t *test) {
    CHECK(test, reads("{\"a.b\":1,\"a\":{\"b.c\":2}}"));
    check_field(test, FIELD_A_B, USAGE_FIELD_MISSING, "");
    check_field(test, FIELD_A_B_C, USAGE_FIELD_MISSING, "");
    CHECK(test, reads("{\"\":{\"a\":1,\"a.b\":2}}"));
    check_field(test, FIELD_A, USAGE_FIELD_MISSING, "");
}

static void t_a_repeated_field_is_refused(ctest_t *test) {
    CHECK(test, !reads("{\"a\":1,\"a\":2}"));
    check_field(test, FIELD_A, USAGE_FIELD_MISSING, "");
    CHECK(test, reads("{\"x\":1,\"x\":2,\"a\":3}"));
}

static core_str_t key_line(size_t length, const char *rest) {
    size_t end = strlen(rest);
    memcpy(line_text, "{\"", 2);
    memset(line_text + 2, 'a', length);
    memcpy(line_text + 2 + length, rest, end);
    return (core_str_t){line_text, 2 + length + end};
}

static void t_a_path_ends_at_its_limit(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof long_path - 1, USAGE_PATH_BYTES);
    CHECK(test, reads_bytes(key_line(USAGE_PATH_BYTES, "\":1}")));
    check_field(test, FIELD_LONG, USAGE_FIELD_NUMBER, "1");
    CHECK(test, reads_bytes(key_line(USAGE_PATH_BYTES, "\":{\"b\":1,\"b\":{\"c\":1}}}")));
    check_field(test, FIELD_LONG, USAGE_FIELD_OBJECT, "");
    CHECK(test, reads_bytes(key_line(USAGE_PATH_BYTES - 1, "\":{\"b\":1}}")));
    CHECK(test, reads_bytes(key_line(USAGE_PATH_BYTES + 1, "\":{\"b\":1},\"a\":{\"b\":7}}")));
    check_field(test, FIELD_LONG, USAGE_FIELD_MISSING, "");
    check_field(test, FIELD_A_B, USAGE_FIELD_NUMBER, "7");
}

static void t_a_value_that_does_not_fit_is_other(ctest_t *test) {
    static const char start[] = "{\"a\":\"";
    size_t length;
    CHECK(test, reads("{\"a\":\"x\\ny\"}"));
    check_field(test, FIELD_A, USAGE_FIELD_OTHER, "");
    CHECK(test, reads("{\"a\":\"\\u00e4\"}"));
    check_field(test, FIELD_A, USAGE_FIELD_OTHER, "");
    for (length = USAGE_TEXT_BYTES; length < LINE_BYTES / 2; length++) {
        memcpy(line_text, start, sizeof start - 1);
        memset(line_text + sizeof start - 1, 'v', length);
        memcpy(line_text + sizeof start - 1 + length, "\"}", 2);
        CHECK(test, reads_bytes((core_str_t){line_text, sizeof start + 1 + length}));
        CHECK_EQ_U64(test, fields[FIELD_A].kind, length == USAGE_TEXT_BYTES ? USAGE_FIELD_TEXT : USAGE_FIELD_OTHER);
        CHECK_EQ_U64(test, strlen(fields[FIELD_A].text), length == USAGE_TEXT_BYTES ? USAGE_TEXT_BYTES : 0);
    }
}

static bool reads_nested(size_t depth) {
    memset(line_text, '[', depth);
    memset(line_text + depth, ']', depth);
    return reads_bytes((core_str_t){line_text, 2 * depth});
}

static void t_the_depth_ends_at_its_limit(ctest_t *test) {
    CHECK(test, reads_nested(JPULL_DEPTH_CAP));
    CHECK(test, !reads_nested(JPULL_DEPTH_CAP + 1));
}

static void t_a_broken_line_leaves_nothing(ctest_t *test) {
    static const char *const broken[] = {
        "", "{", "{\"a\":1", "{\"a\":1}}", "{\"a\":1} x", "{\"a\":01}", "{\"a\":\"\xff\"}"};
    static const usage_field empty[FIELDS];
    static const usage_fields_work clean;
    uint32_t index;
    for (index = 0; index < sizeof broken / sizeof broken[0]; index++) {
        CHECK(test, !reads(broken[index]));
        CHECK(test, memcmp(fields, empty, sizeof empty) == 0);
        CHECK(test, memcmp(&work, &clean, sizeof clean) == 0);
    }
}

CTEST_SUITE("usage_fields_read", {"each_kind_of_value_is_told_apart", t_each_kind_of_value_is_told_apart},
            {"values_inside_arrays_are_never_read", t_values_inside_arrays_are_never_read},
            {"only_the_full_path_counts", t_only_the_full_path_counts},
            {"a_key_with_a_dot_or_no_name_is_no_path", t_a_key_with_a_dot_or_no_name_is_no_path},
            {"a_repeated_field_is_refused", t_a_repeated_field_is_refused},
            {"a_path_ends_at_its_limit", t_a_path_ends_at_its_limit},
            {"a_value_that_does_not_fit_is_other", t_a_value_that_does_not_fit_is_other},
            {"the_depth_ends_at_its_limit", t_the_depth_ends_at_its_limit},
            {"a_broken_line_leaves_nothing", t_a_broken_line_leaves_nothing})
