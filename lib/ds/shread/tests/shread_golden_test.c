#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/shread/tests/shread_golden.h"
#include "lib/ds/shread/tests/shread_kit.h"

enum { WHOLE = 1 << 20 };

static shread_kit_said g_said;

static void compare(ctest_t *test, size_t budget, size_t room) {
    CHECK(test, shread_kit_open());
    CHECK(test, shread_golden_row_count >= 80);
    for (size_t index = 0; index < shread_golden_row_count; index++) {
        const shread_golden_row *row = &shread_golden_rows[index];
        shread_kit_asked asked = {row->words, core_str_from_cstr(row->input), row->input_is_file, budget, room};
        shread_kit_run(&asked, &g_said);
        CHECK(test, !g_said.over);
        CHECK_EQ_STR(test, g_said.answer == SHREAD_DONE ? row->words : "not done", row->words);
        CHECK_EQ_STR(test, g_said.exit_code == row->exit_code ? row->words : "another exit code", row->words);
        CHECK_EQ_STR(test, strcmp(g_said.output, row->output) == 0 ? row->words : "another output", row->words);
        CHECK_EQ_STR(test, g_said.output, row->output);
        CHECK_EQ_STR(test, g_said.errors, row->errors);
    }
}

static void t_every_line_answers_like_the_real_programs(ctest_t *test) {
    compare(test, WHOLE, SHREAD_KIT_ROOM);
}

static void t_small_pieces_give_the_same_answers(ctest_t *test) {
    compare(test, 1, SHREAD_KIT_ROOM);
    compare(test, 7, 3);
    compare(test, WHOLE, 1);
}

CTEST_SUITE("shread_golden", {"every_line_answers_like_the_real_programs", t_every_line_answers_like_the_real_programs},
            {"small_pieces_give_the_same_answers", t_small_pieces_give_the_same_answers})
