#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/view/diffrows/diffrows.h"
#include "lib/view/diffrows/tests/diffrows_kit.h"

enum { CHANGES = 200, CONTEXTS = 5, LONGEST_RUN = 30, SEED = 1594, SHIFT_FIRST = 13, SHIFT_SECOND = 7, SHIFT_THIRD = 17, HALF = 32 };

static const uint32_t contexts[CONTEXTS] = {0, 1, 3, 12, 25};
static diffrows g_rows;
static kit_change g_change;
static kit_file g_old;
static kit_file g_new;
static char g_patch[KIT_CHANGE_BYTES];
static uint64_t g_seed;

static uint32_t below(uint32_t limit) {
    g_seed ^= g_seed << SHIFT_FIRST;
    g_seed ^= g_seed >> SHIFT_SECOND;
    g_seed ^= g_seed << SHIFT_THIRD;
    return (uint32_t)((g_seed >> HALF) % limit);
}

static void add_run(diffrows_kind kind, uint32_t lines) {
    for (uint32_t line = 0; line < lines && g_change.count < KIT_STEPS; line++) {
        g_change.kinds[g_change.count] = kind;
        g_change.words[g_change.count++] = (uint8_t)below(KIT_WORDS);
    }
}

static void make_change(uint32_t number) {
    uint32_t runs = 1u + below(LONGEST_RUN);
    g_change.count = 0;
    g_change.context = contexts[number % CONTEXTS];
    g_change.old_open = below(2) == 0;
    g_change.new_open = below(2) == 0;
    g_change.bare_blanks = below(2) == 0;
    for (uint32_t run = 0; run < runs; run++) {
        add_run(DIFFROWS_SAME, below(LONGEST_RUN));
        add_run(DIFFROWS_REMOVED, below(4));
        add_run(DIFFROWS_ADDED, below(4));
    }
    diffrows_kit_settle(&g_change);
    diffrows_kit_file_of(&g_change, DIFFROWS_ADDED, &g_old);
    diffrows_kit_file_of(&g_change, DIFFROWS_REMOVED, &g_new);
}

static bool index_change(void) {
    core_buf_t patch;
    if (!core_buf_init(&patch, g_patch, sizeof g_patch)) return false;
    diffrows_kit_write(&g_change, &patch);
    return !core_buf_overflow(&patch) && diffrows_index(&g_rows, core_buf_str(&patch)).answer == DIFFROWS_READ;
}

static void t_every_line_has_its_number(ctest_t *test) {
    uint32_t good = 0;
    uint32_t open_ends = 0;
    g_seed = SEED;
    for (uint32_t number = 0; number < CHANGES; number++) {
        make_change(number);
        open_ends += g_old.open || g_new.open ? 1u : 0u;
        good += index_change() && diffrows_kit_rows_fit(&g_rows, &g_old, &g_new) ? 1u : 0u;
    }
    CHECK_EQ_U64(test, good, CHANGES);
    CHECK(test, open_ends > CHANGES / 4);
}

static void t_a_row_and_its_place_go_there_and_back(ctest_t *test) {
    uint32_t good = 0;
    uint32_t opened = 0;
    g_seed = SEED;
    for (uint32_t number = 0; number < CHANGES; number++) {
        bool folded;
        make_change(number);
        folded = index_change() && diffrows_kit_goes_back(&g_rows, 1);
        opened += diffrows_kit_unfold_all(&g_rows);
        good += folded && diffrows_kit_goes_back(&g_rows, 1) && diffrows_kit_rows_fit(&g_rows, &g_old, &g_new) ? 1u : 0u;
    }
    CHECK_EQ_U64(test, good, CHANGES);
    CHECK(test, opened > CHANGES);
}

static void t_windows_in_any_order_are_one_large_window(ctest_t *test) {
    uint32_t good = 0;
    g_seed = SEED;
    for (uint32_t number = 0; number < CHANGES; number++) {
        bool folded;
        make_change(number);
        folded = index_change() && diffrows_kit_windows_fit(&g_rows, 1u + number % LONGEST_RUN);
        (void)diffrows_kit_unfold_all(&g_rows);
        good += folded && diffrows_kit_windows_fit(&g_rows, 1u + number % LONGEST_RUN) ? 1u : 0u;
    }
    CHECK_EQ_U64(test, good, CHANGES);
}

static void t_a_missing_newline_is_a_mark_and_no_line(ctest_t *test) {
    diffrows_result result = diffrows_kit_index(&g_rows,
                                       "diff --git a/one b/one\n--- a/one\n+++ b/one\n@@ -1,2 +1,3 @@\n same\n-last\n"
                                       "\\ No newline at end of file\n+last\n+more\n\\ No newline at end of file\n");
    CHECK_EQ_U64(test, result.answer, DIFFROWS_READ);
    CHECK_EQ_U64(test, result.number, 5);
    CHECK_EQ_U64(test, diffrows_kit_line(&g_rows, 2)->old_number, 2);
    CHECK(test, diffrows_kit_line(&g_rows, 2)->without_newline);
    CHECK_EQ_U64(test, diffrows_kit_line(&g_rows, 3)->new_number, 2);
    CHECK(test, !diffrows_kit_line(&g_rows, 3)->without_newline);
    CHECK_EQ_U64(test, diffrows_kit_line(&g_rows, 4)->new_number, 3);
    CHECK(test, diffrows_kit_line(&g_rows, 4)->without_newline);
}

static void t_a_patch_may_end_without_a_newline(ctest_t *test) {
    CHECK_EQ_U64(test, diffrows_kit_index(&g_rows, "diff --git a/one b/one\n@@ -0,0 +1 @@\n+last").answer, DIFFROWS_READ);
    CHECK_EQ_STR(test, diffrows_kit_line(&g_rows, 1)->text, "last");
    CHECK_EQ_U64(test, diffrows_kit_line(&g_rows, 1)->new_number, 1);
}

CTEST_SUITE("diffrows_lines",
            {"every_line_has_its_number", t_every_line_has_its_number},
            {"a_row_and_its_place_go_there_and_back", t_a_row_and_its_place_go_there_and_back},
            {"windows_in_any_order_are_one_large_window", t_windows_in_any_order_are_one_large_window},
            {"a_missing_newline_is_a_mark_and_no_line", t_a_missing_newline_is_a_mark_and_no_line},
            {"a_patch_may_end_without_a_newline", t_a_patch_may_end_without_a_newline})
