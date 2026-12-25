#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/shrun/tests/shrun_golden.h"
#include "lib/ds/shrun/tests/shrun_kit.h"

enum {
    SHRUN_GOLDEN_BIG_BUDGET = 1000000,
    SHRUN_GOLDEN_MAX_TURNS = 1000000
};

static shrun_kit_said g_said;

static void check_rows(ctest_t *test, size_t budget) {
    CHECK(test, shrun_golden_row_count >= 90u);
    for (size_t index = 0; index < shrun_golden_row_count; index++) {
        const shrun_golden_row *row = &shrun_golden_rows[index];
        CHECK(test, shrun_kit_open());
        shrun_kit_run(row->line, budget, &g_said);
        CHECK(test, g_said.answer == SHRUN_DONE);
        CHECK(test, g_said.turns <= SHRUN_GOLDEN_MAX_TURNS);
        CHECK(test, g_said.clean);
        CHECK(test, g_said.tree_same);
        CHECK_EQ_U64(test, g_said.exit_code, row->exit_code);
        CHECK_EQ_STR(test, g_said.output, row->output);
        CHECK_EQ_STR(test, g_said.errors, row->errors);
        CHECK_EQ_STR(test, g_said.changes, row->changes);
    }
}

static void t_each_line_says_what_bash_says(ctest_t *test) {
    check_rows(test, SHRUN_GOLDEN_BIG_BUDGET);
}

static void t_small_turns_say_the_same(ctest_t *test) {
    check_rows(test, 1);
}

CTEST_SUITE("shrun_golden",
            {"each_line_says_what_bash_says", t_each_line_says_what_bash_says},
            {"small_turns_say_the_same", t_small_turns_say_the_same})
