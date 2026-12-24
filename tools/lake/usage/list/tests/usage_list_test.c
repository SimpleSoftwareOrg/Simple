#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/lake/usage/list/usage_list.h"

enum { CAPACITY = 4, LINE_BYTES = 1024 };

static const usage_list_kind kind_rows[] = {{"rows", 1}, {"stream", 2}, {"claude", 1}};
static const usage_list_kinds kinds = {kind_rows, 3};

static usage_source sources[CAPACITY];
static slotindex path_index;
static usage_list list = {sources, &path_index, CAPACITY, 0, 0};
static char line_text[LINE_BYTES];

static usage_list_rc reads(const char *text) {
    return usage_list_read(&list, core_str_from_cstr(text), &kinds);
}

static bool equals(core_str_t text, const char *expected) {
    return core_str_eq(text, core_str_from_cstr(expected));
}

static void check_refused(ctest_t *test, const char *text, usage_list_rc result, uint32_t line) {
    CHECK_EQ_U64(test, reads(text), result);
    CHECK_EQ_U64(test, list.line, line);
    CHECK_EQ_U64(test, list.count, 0);
}

static void t_a_list_gives_its_files_in_order(ctest_t *test) {
    CHECK_EQ_U64(test,
                 reads("claude\tlamp\t-\t7\t100\t5\t/logs/b file.jsonl\n"
                       "rows\t-\tmodel-a\t18446744073709551615\t0\t6\t/logs/a\n"
                       "stream\t-\t-\t0\t1\t0\t/logs/\xc3\xa4\n"),
                 USAGE_LIST_OK);
    CHECK_EQ_U64(test, list.count, 3);
    CHECK(test, equals(sources[0].account, "lamp") && equals(sources[0].model, "") &&
                    equals(sources[0].path, "/logs/b file.jsonl"));
    CHECK_EQ_U64(test, sources[0].kind, 2);
    CHECK_EQ_U64(test, sources[0].inode, 7);
    CHECK_EQ_U64(test, sources[0].size, 100);
    CHECK_EQ_I64(test, sources[0].changed_us, 5);
    CHECK(test, equals(sources[1].account, "") && equals(sources[1].model, "model-a"));
    CHECK_EQ_U64(test, sources[1].inode, UINT64_MAX);
    CHECK(test, equals(sources[2].path, "/logs/\xc3\xa4"));
}

static void t_an_empty_list_has_no_files(ctest_t *test) {
    CHECK_EQ_U64(test, reads(""), USAGE_LIST_OK);
    CHECK_EQ_U64(test, list.count, 0);
}

static void t_an_unsorted_list_is_refused(ctest_t *test) {
    check_refused(test, "stream\t-\t-\t1\t1\t5\t/a\nrows\t-\t-\t1\t1\t6\t/b\n", USAGE_LIST_UNSORTED, 2);
    check_refused(test, "rows\t-\t-\t1\t1\t5\t/a\nclaude\t-\t-\t1\t1\t4\t/b\n", USAGE_LIST_UNSORTED, 2);
    CHECK_EQ_U64(test, reads("rows\t-\t-\t1\t1\t9\t/b\nstream\t-\t-\t1\t1\t5\t/a\n"), USAGE_LIST_OK);
}

static void t_equal_change_times_are_ordered_by_path(ctest_t *test) {
    CHECK_EQ_U64(test, reads("rows\t-\t-\t1\t1\t5\t/a\nrows\t-\t-\t1\t1\t5\t/a b\nclaude\t-\t-\t1\t1\t5\t/a\xc3\n"),
                 USAGE_LIST_OK);
    check_refused(test, "rows\t-\t-\t1\t1\t5\t/b\nrows\t-\t-\t1\t1\t5\t/a\n", USAGE_LIST_UNSORTED, 2);
    check_refused(test, "rows\t-\t-\t1\t1\t5\t/ab\nrows\t-\t-\t1\t1\t5\t/a\n", USAGE_LIST_UNSORTED, 2);
}

static void t_a_repeated_path_is_refused(ctest_t *test) {
    check_refused(test, "rows\t-\t-\t1\t1\t5\t/a\nrows\t-\t-\t1\t1\t5\t/a\n", USAGE_LIST_REPEATED, 2);
    check_refused(test, "rows\t-\t-\t1\t1\t5\t/a\nrows\t-\t-\t1\t1\t6\t/b\nstream\t-\t-\t2\t1\t9\t/a\n",
                  USAGE_LIST_REPEATED, 3);
    CHECK_EQ_U64(test, reads("rows\t-\t-\t1\t1\t5\t/a\n"), USAGE_LIST_OK);
}

static void t_a_malformed_line_is_refused(ctest_t *test) {
    static const char *const wrong[] = {
        "\n",
        "rows\n",
        "other\t-\t-\t1\t1\t5\t/a\n",
        "row\t-\t-\t1\t1\t5\t/a\n",
        "\t-\t-\t1\t1\t5\t/a\n",
        "rows\t\t-\t1\t1\t5\t/a\n",
        "rows\t-\t\t1\t1\t5\t/a\n",
        "rows\t-\t-\t\t1\t5\t/a\n",
        "rows\t-\t-\t1\t1\t5\n",
        "rows\t-\t-\t1\t1\t5\t\n",
        "rows\t-\t-\t1\t1\t5\t/a\tb\n",
        "rows\t-\t-\t1\t1\t5\t/a\r\n",
        "rows\t-\t-\t1\t1\t5\t/a\x7f\n",
        "rows\t-\t-\t1\t1\t5\t/a",
        "rows\t-\t-\t01\t1\t5\t/a\n",
        "rows\t-\t-\t1\t-1\t5\t/a\n",
        "rows\t-\t-\t1\t18446744073709551616\t5\t/a\n",
        "rows\t-\t-\t1\t1\t9223372036854775808\t/a\n",
        "rows\tl\xc3\xa4mp\t-\t1\t1\t5\t/a\n",
        "rows\taaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\t-\t1\t1\t5\t/a\n",
        "rows\t-\taaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\t1\t1\t5\t/a\n",
    };
    uint32_t index;
    for (index = 0; index < sizeof wrong / sizeof wrong[0]; index++) {
        check_refused(test, wrong[index], USAGE_LIST_MALFORMED, 1);
    }
    check_refused(test, "rows\t-\t-\t1\t1\t5\t/a\n\n", USAGE_LIST_MALFORMED, 2);
}

static usage_list_rc reads_path(size_t length) {
    static const char start[] = "rows\t-\t-\t1\t1\t5\t";
    memcpy(line_text, start, sizeof start - 1);
    memset(line_text + sizeof start - 1, 'p', length);
    line_text[sizeof start - 1 + length] = '\n';
    return usage_list_read(&list, (core_str_t){line_text, sizeof start + length}, &kinds);
}

static void t_a_path_has_at_most_512_bytes(ctest_t *test) {
    CHECK_EQ_U64(test, reads_path(512), USAGE_LIST_OK);
    CHECK_EQ_U64(test, sources[0].path.len, 512);
    CHECK_EQ_U64(test, reads_path(513), USAGE_LIST_MALFORMED);
}

static void t_a_list_above_the_capacity_is_refused(ctest_t *test) {
    CHECK_EQ_U64(
        test,
        reads("rows\t-\t-\t1\t1\t5\t/a\nrows\t-\t-\t1\t1\t5\t/b\nrows\t-\t-\t1\t1\t5\t/c\nrows\t-\t-\t1\t1\t5\t/d\n"),
        USAGE_LIST_OK);
    check_refused(test,
                  "rows\t-\t-\t1\t1\t5\t/a\nrows\t-\t-\t1\t1\t5\t/b\nrows\t-\t-\t1\t1\t5\t/c\nrows\t-\t-\t1\t1\t5\t/d\n"
                  "rows\t-\t-\t1\t1\t5\t/e\n",
                  USAGE_LIST_FULL, 5);
}

CTEST_SUITE("usage_list", {"a_list_gives_its_files_in_order", t_a_list_gives_its_files_in_order},
            {"an_empty_list_has_no_files", t_an_empty_list_has_no_files},
            {"an_unsorted_list_is_refused", t_an_unsorted_list_is_refused},
            {"equal_change_times_are_ordered_by_path", t_equal_change_times_are_ordered_by_path},
            {"a_repeated_path_is_refused", t_a_repeated_path_is_refused},
            {"a_malformed_line_is_refused", t_a_malformed_line_is_refused},
            {"a_path_has_at_most_512_bytes", t_a_path_has_at_most_512_bytes},
            {"a_list_above_the_capacity_is_refused", t_a_list_above_the_capacity_is_refused})
