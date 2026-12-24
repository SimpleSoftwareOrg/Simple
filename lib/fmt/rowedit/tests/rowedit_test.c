#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/rowedit/rowedit.h"
#include "lib/fmt/rowedit/shared_table.h"

enum { TEST_ROOM = 8192, TEST_ROWS = 5, TEST_YOURS = 3 };

typedef struct rowedit_step {
    char room[TEST_ROOM];
    core_buf_t into;
    rowedit_answer answer;
} rowedit_step;

static rowedit_step test_first;
static rowedit_step test_second;
static rowedit_step test_other;
static char test_wanted[TEST_ROOM];

static core_str_t rowedit_test_table(void) {
    return (core_str_t){(const char *)shared_table, shared_table_len};
}

static rowedit_row rowedit_test_end(const char *line) {
    return (rowedit_row){.kind = ROWEDIT_END, .new_text = core_str_from_cstr(line)};
}

static rowedit_row rowedit_test_list(const char *key, const char *element) {
    return (rowedit_row){.kind = ROWEDIT_LIST, .key = core_str_from_cstr(key), .new_text = core_str_from_cstr(element)};
}

static rowedit_row rowedit_test_swap(const char *before, const char *after) {
    return (rowedit_row){
        .kind = ROWEDIT_SWAP, .old_text = core_str_from_cstr(before), .new_text = core_str_from_cstr(after)};
}

static rowedit_row rowedit_test_drop(const char *key, const char *before) {
    return (rowedit_row){.kind = ROWEDIT_DROP, .key = core_str_from_cstr(key), .old_text = core_str_from_cstr(before)};
}

static core_str_t rowedit_test_apply(rowedit_step *step, core_str_t text, rowedit_row row) {
    (void)core_buf_init(&step->into, step->room, sizeof step->room);
    step->answer = rowedit_apply(&step->into, text, &row);
    return core_buf_str(&step->into);
}

static core_str_t rowedit_test_replaced(ctest_t *test, const char *before, const char *after) {
    core_buf_t into;
    core_str_t head;
    core_str_t tail;
    CHECK(test, core_str_split_once(rowedit_test_table(), core_str_from_cstr(before), &head, &tail));
    CHECK(test, core_buf_init(&into, test_wanted, sizeof test_wanted));
    core_buf_put_str(&into, head);
    core_buf_put_str(&into, core_str_from_cstr(after));
    core_buf_put_str(&into, tail);
    CHECK(test, !core_buf_overflow(&into));
    return core_buf_str(&into);
}

static void rowedit_test_same(ctest_t *test, core_str_t got, core_str_t wanted) {
    CHECK_EQ_MEM(test, got.ptr, got.len, wanted.ptr, wanted.len);
}

static void rowedit_test_once(ctest_t *test, rowedit_row row, const char *before, const char *after) {
    core_str_t got = rowedit_test_apply(&test_first, rowedit_test_table(), row);
    CHECK_EQ_I64(test, test_first.answer.code, ROWEDIT_CHANGED);
    rowedit_test_same(test, got, rowedit_test_replaced(test, before, after));
    rowedit_test_same(test, rowedit_test_apply(&test_second, got, row), got);
    CHECK_EQ_I64(test, test_second.answer.code, ROWEDIT_SAME);
}

static void rowedit_test_refused(ctest_t *test, rowedit_row row, rowedit_code code, size_t count) {
    CHECK_EQ_U64(test, rowedit_test_apply(&test_first, rowedit_test_table(), row).len, 0u);
    CHECK_EQ_I64(test, test_first.answer.code, code);
    CHECK_EQ_U64(test, test_first.answer.count, count);
}

static void an_end_row_is_a_new_last_line(ctest_t *test) {
    rowedit_test_once(test, rowedit_test_end("# one more"), "reason = \"implements ports_kfs_ops_t.read_all\"\n",
                      "reason = \"implements ports_kfs_ops_t.read_all\"\n# one more\n");
}

static void an_end_row_may_be_a_block_of_lines(ctest_t *test) {
    rowedit_test_once(test, rowedit_test_end("[[limits.allow]]\nfile = \"lib/new.c\"\nallowed = 5"),
                      "reason = \"implements ports_kfs_ops_t.read_all\"\n",
                      "reason = \"implements ports_kfs_ops_t.read_all\"\n[[limits.allow]]\nfile = \"lib/new.c\"\n"
                      "allowed = 5\n");
}

static void a_list_row_stands_in_the_list_of_that_name(ctest_t *test) {
    rowedit_test_once(test, rowedit_test_list("checked", "\"tools/new\""), "\"tools/nodelab\"]\n",
                      "\"tools/nodelab\",\n    \"tools/new\",\n]\n");
    rowedit_test_once(test, rowedit_test_list("runtime_may_use", "\"lib/new\""), "runtime_may_use = [\"lib/base\"]\n",
                      "runtime_may_use = [\"lib/base\",\n    \"lib/new\",\n]\n");
    rowedit_test_once(test, rowedit_test_list("fragments", "\"lib/new.h\""),
                      "    \"systems/front/system/front_families_trade.h\",\n",
                      "    \"systems/front/system/front_families_trade.h\",\n    \"lib/new.h\",\n");
    rowedit_test_once(test, rowedit_test_list("roots", "\"lib/new\""), "roots = []\n",
                      "roots = [\n    \"lib/new\",\n]\n");
}

static void an_element_that_stands_already_changes_nothing(ctest_t *test) {
    core_str_t table = rowedit_test_table();
    rowedit_test_same(test, rowedit_test_apply(&test_first, table, rowedit_test_list("checked", "\"lib/draw\"")),
                      table);
    CHECK_EQ_I64(test, test_first.answer.code, ROWEDIT_SAME);
}

static void a_swap_row_changes_the_one_place(ctest_t *test) {
    rowedit_test_once(test, rowedit_test_swap("\"systems/pictures\"]", "\"systems/pictures\", \"systems/new\"]"),
                      "\"systems/pictures\"]", "\"systems/pictures\", \"systems/new\"]");
    rowedit_test_once(test, rowedit_test_swap("allowed = 5", "allowed = 6"), "allowed = 5", "allowed = 6");
}

static void a_drop_row_takes_out_one_line_or_one_element(ctest_t *test) {
    rowedit_test_once(
        test,
        rowedit_test_drop("",
                          "# An exception is a [[limits.allow]] entry with file, function, "
                          "measure, allowed and reason; the lead adds them."),
        "# An exception is a [[limits.allow]] entry with file, function, measure, allowed and reason; the "
        "lead adds them.\n",
        "");
    rowedit_test_once(test, rowedit_test_drop("checked", "\"lib/io/posix_proc\""),
                      "           \"lib/io/posix_proc\",\n", "");
    rowedit_test_once(test, rowedit_test_drop("exempt", "\"lib/ds\""),
                      "\"lib/base\", \"lib/ds\", \"lib/fmt\", \"lib/io\", ", "\"lib/base\", \"lib/fmt\", \"lib/io\", ");
    rowedit_test_once(test, rowedit_test_drop("checked", "\"tools/e2e\""), "\"lib/draw\", \"tools/e2e\",\n",
                      "\"lib/draw\",\n");
}

static void a_swap_that_stands_twice_is_refused(ctest_t *test) {
    rowedit_test_refused(test, rowedit_test_swap("root = \"apps/", "root = \"other/"), ROWEDIT_NOT_ONCE, 4u);
    rowedit_test_refused(test, rowedit_test_swap("\"systems/desk\"", "\"systems/bench\""), ROWEDIT_NOT_ONCE, 2u);
}

static void a_row_that_no_longer_fits_is_refused_with_the_count(ctest_t *test) {
    rowedit_test_refused(test, rowedit_test_swap("allowed = 7", "allowed = 8"), ROWEDIT_NOT_ONCE, 0u);
    rowedit_test_refused(test, rowedit_test_list("gone", "\"lib/new\""), ROWEDIT_NOT_ONE_LIST, 0u);
    rowedit_test_refused(test, rowedit_test_list("systems", "\"systems/new\""), ROWEDIT_NOT_ONE_LIST, 4u);
    rowedit_test_refused(test, rowedit_test_drop("gone", "\"lib/new\""), ROWEDIT_NOT_ONE_LIST, 0u);
    rowedit_test_refused(test, rowedit_test_drop("", "[[application]]"), ROWEDIT_NOT_ONCE, 4u);
}

static size_t rowedit_test_line_count(core_str_t text, core_str_t line) {
    core_str_t rest = text;
    core_str_t next;
    size_t count = 0;
    while (rest.len > 0u) {
        (void)core_str_split_once(rest, core_str_from_cstr("\n"), &next, &rest);
        count += core_str_eq(next, line) ? 1u : 0u;
    }
    return count;
}

static void rowedit_test_same_lines(ctest_t *test, core_str_t left, core_str_t right) {
    core_str_t rest = left;
    core_str_t line;
    CHECK_EQ_U64(test, left.len, right.len);
    while (rest.len > 0u) {
        (void)core_str_split_once(rest, core_str_from_cstr("\n"), &line, &rest);
        CHECK_EQ_U64(test, rowedit_test_line_count(left, line), rowedit_test_line_count(right, line));
    }
}

static void rowedit_test_both_orders(ctest_t *test, rowedit_row mine, rowedit_row yours) {
    core_str_t left =
        rowedit_test_apply(&test_second, rowedit_test_apply(&test_first, rowedit_test_table(), mine), yours);
    core_str_t right =
        rowedit_test_apply(&test_other, rowedit_test_apply(&test_first, rowedit_test_table(), yours), mine);
    CHECK_EQ_I64(test, test_second.answer.code, ROWEDIT_CHANGED);
    CHECK_EQ_I64(test, test_other.answer.code, ROWEDIT_CHANGED);
    rowedit_test_same_lines(test, left, right);
}

static rowedit_row rowedit_test_mine(uint32_t place) {
    switch (place) {
        case 0u: return rowedit_test_end("# mine");
        case 1u: return rowedit_test_list("checked", "\"tools/mine\"");
        case 2u: return rowedit_test_swap("allowed = 5", "allowed = 6");
        case 3u: return rowedit_test_drop("checked", "\"tools/bench\"");
        default: return rowedit_test_drop("checked", "\"tools/nodelab\"");
    }
}

static rowedit_row rowedit_test_yours(uint32_t place) {
    switch (place) {
        case 0u: return rowedit_test_end("# yours");
        case 1u: return rowedit_test_list("checked", "\"tools/yours\"");
        default: return rowedit_test_drop("checked", "\"tools/hwmeter\"");
    }
}

static void rowedit_test_with_yours(ctest_t *test, rowedit_row yours) {
    for (uint32_t place = 0; place < TEST_ROWS; place++) {
        rowedit_test_both_orders(test, rowedit_test_mine(place), yours);
    }
}

static void rowedit_test_last_gone(ctest_t *test, const char *key, const char *last) {
    rowedit_test_both_orders(test, rowedit_test_drop(key, last), rowedit_test_list(key, "\"lib/yours\""));
}

static void two_rows_of_two_agents_come_out_the_same_in_both_orders(ctest_t *test) {
    static const char *const keys[] = {"checked", "driver_may_use", "fragments", "runtime_may_use", "roots"};
    for (size_t place = 0; place < sizeof keys / sizeof keys[0]; place++) {
        rowedit_test_both_orders(test, rowedit_test_list(keys[place], "\"lib/mine\""),
                                 rowedit_test_list(keys[place], "\"lib/yours\""));
    }
    for (uint32_t place = 0; place < TEST_YOURS; place++) {
        rowedit_test_with_yours(test, rowedit_test_yours(place));
    }
    rowedit_test_last_gone(test, "exempt", "\"lib/io/posix_proc/os\"");
    rowedit_test_last_gone(test, "runtime_may_use", "\"lib/base\"");
}

CTEST_SUITE("rowedit_test", {"an_end_row_is_a_new_last_line", an_end_row_is_a_new_last_line},
            {"an_end_row_may_be_a_block_of_lines", an_end_row_may_be_a_block_of_lines},
            {"a_list_row_stands_in_the_list_of_that_name", a_list_row_stands_in_the_list_of_that_name},
            {"an_element_that_stands_already_changes_nothing", an_element_that_stands_already_changes_nothing},
            {"a_swap_row_changes_the_one_place", a_swap_row_changes_the_one_place},
            {"a_drop_row_takes_out_one_line_or_one_element", a_drop_row_takes_out_one_line_or_one_element},
            {"a_swap_that_stands_twice_is_refused", a_swap_that_stands_twice_is_refused},
            {"a_row_that_no_longer_fits_is_refused_with_the_count",
             a_row_that_no_longer_fits_is_refused_with_the_count},
            {"two_rows_of_two_agents_come_out_the_same_in_both_orders",
             two_rows_of_two_agents_come_out_the_same_in_both_orders})
