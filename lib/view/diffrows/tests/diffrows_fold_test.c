#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/view/diffrows/diffrows.h"
#include "lib/view/diffrows/tests/diffrows_kit.h"

enum { WORD = 1, EDGE = 8, MANY = 20 };

static diffrows g_rows;
static kit_change g_change;
static char g_patch[KIT_CHANGE_BYTES];

static void add_run(diffrows_kind kind, uint32_t lines) {
    for (uint32_t line = 0; line < lines; line++) {
        g_change.kinds[g_change.count] = kind;
        g_change.words[g_change.count++] = WORD;
    }
}

static uint32_t rows_with(uint32_t before, uint32_t between, uint32_t after) {
    core_buf_t patch;
    g_change = (kit_change){.context = KIT_STEPS};
    add_run(DIFFROWS_SAME, before);
    add_run(DIFFROWS_ADDED, 1);
    add_run(DIFFROWS_SAME, between);
    add_run(DIFFROWS_REMOVED, 1);
    add_run(DIFFROWS_SAME, after);
    if (!core_buf_init(&patch, g_patch, sizeof g_patch)) return 0;
    diffrows_kit_write(&g_change, &patch);
    return diffrows_index(&g_rows, core_buf_str(&patch)).answer == DIFFROWS_READ ? g_rows.row_count : 0;
}

static void check_fold(ctest_t *test, uint32_t row, const char *text, uint32_t old_number) {
    const diffrows_line *line = diffrows_kit_line(&g_rows, row);
    CHECK_EQ_U64(test, line->kind, DIFFROWS_FOLDED);
    CHECK_EQ_STR(test, line->text, text);
    CHECK_EQ_U64(test, line->length, 17);
    CHECK_EQ_U64(test, line->old_number, old_number);
}

static void t_eight_lines_stay_open(ctest_t *test) {
    CHECK_EQ_U64(test, rows_with(EDGE, EDGE, EDGE), 1 + 3 * EDGE + 2);
    CHECK_EQ_U64(test, g_rows.fold_count, 0);
}

static void t_a_part_before_the_first_change(ctest_t *test) {
    CHECK_EQ_U64(test, rows_with(EDGE + 1, 0, 0), 1 + 1 + 3 + 2);
    check_fold(test, 1, "6 unchanged lines", 1);
    CHECK_EQ_U64(test, diffrows_kit_line(&g_rows, 1)->new_number, 1);
    CHECK_EQ_U64(test, diffrows_kit_line(&g_rows, 2)->old_number, 7);
    CHECK_EQ_U64(test, diffrows_kit_line(&g_rows, 5)->kind, DIFFROWS_ADDED);
}

static void t_a_part_between_two_changes(ctest_t *test) {
    CHECK_EQ_U64(test, rows_with(0, EDGE + 1, 0), 1 + 1 + 3 + 1 + 3 + 1);
    CHECK_EQ_U64(test, diffrows_kit_line(&g_rows, 4)->kind, DIFFROWS_SAME);
    check_fold(test, 5, "3 unchanged lines", 4);
    CHECK_EQ_U64(test, diffrows_kit_line(&g_rows, 5)->new_number, 5);
    CHECK_EQ_U64(test, diffrows_kit_line(&g_rows, 6)->old_number, 7);
    CHECK_EQ_U64(test, diffrows_kit_line(&g_rows, 9)->kind, DIFFROWS_REMOVED);
}

static void t_a_part_after_the_last_change(ctest_t *test) {
    CHECK_EQ_U64(test, rows_with(0, 0, EDGE + 1), 1 + 2 + 3 + 1);
    CHECK_EQ_U64(test, diffrows_kit_line(&g_rows, 5)->kind, DIFFROWS_SAME);
    check_fold(test, 6, "6 unchanged lines", 5);
    CHECK_EQ_U64(test, diffrows_kit_line(&g_rows, 6)->new_number, 5);
}

static void t_unfold_opens_one(ctest_t *test) {
    CHECK_EQ_U64(test, rows_with(MANY, MANY, MANY), 1 + 4 + 1 + 7 + 1 + 4);
    CHECK(test, !diffrows_unfold(&g_rows, 0));
    CHECK(test, !diffrows_unfold(&g_rows, 2));
    CHECK(test, !diffrows_unfold(&g_rows, g_rows.row_count));
    CHECK(test, diffrows_unfold(&g_rows, 9));
    CHECK(test, !diffrows_unfold(&g_rows, 9));
    CHECK_EQ_U64(test, g_rows.row_count, 18 + 13);
    CHECK_EQ_U64(test, diffrows_kit_line(&g_rows, 1)->kind, DIFFROWS_FOLDED);
    CHECK_EQ_U64(test, diffrows_kit_line(&g_rows, 9)->old_number, 24);
    CHECK_EQ_U64(test, diffrows_kit_line(&g_rows, 22)->old_number, 37);
    CHECK_EQ_U64(test, diffrows_kit_line(&g_rows, 30)->kind, DIFFROWS_FOLDED);
}

static uint32_t row_of(diffrows_side side, uint32_t line) {
    diffrows_target target = {.side = side, .line = line};
    uint32_t row = UINT32_MAX;
    return diffrows_row(&g_rows, &target, &row) ? row : UINT32_MAX;
}

static void t_a_hidden_line_leads_to_its_fold(ctest_t *test) {
    CHECK_EQ_U64(test, rows_with(MANY, 0, 0), 1 + 1 + 3 + 2);
    CHECK_EQ_U64(test, row_of(DIFFROWS_NEW, 1), 1);
    CHECK_EQ_U64(test, row_of(DIFFROWS_NEW, 17), 1);
    CHECK_EQ_U64(test, row_of(DIFFROWS_OLD, 17), 1);
    CHECK_EQ_U64(test, row_of(DIFFROWS_OLD, 18), 2);
    CHECK(test, diffrows_unfold(&g_rows, 1));
    CHECK_EQ_U64(test, row_of(DIFFROWS_NEW, 17), 17);
    CHECK_EQ_U64(test, row_of(DIFFROWS_NEW, 21), 21);
    CHECK_EQ_U64(test, row_of(DIFFROWS_OLD, 21), 22);
}

CTEST_SUITE("diffrows_fold",
            {"eight_lines_stay_open", t_eight_lines_stay_open},
            {"a_part_before_the_first_change", t_a_part_before_the_first_change},
            {"a_part_between_two_changes", t_a_part_between_two_changes},
            {"a_part_after_the_last_change", t_a_part_after_the_last_change}, {"unfold_opens_one", t_unfold_opens_one},
            {"a_hidden_line_leads_to_its_fold", t_a_hidden_line_leads_to_its_fold})
