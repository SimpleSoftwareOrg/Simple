#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/shtext/tests/shtext_golden.h"
#include "lib/ds/shtext/tests/shtext_kit.h"

enum { WHOLE = 1 << 20 };

static shtext_kit_said g_said;

static bool is_inplace(const char *words) {
    return strstr(words, "\037-i\037") != NULL;
}

static void compare(ctest_t *test, size_t budget, size_t room) {
    CHECK(test, shtext_kit_open());
    CHECK(test, shtext_golden_row_count >= 80);
    for (size_t index = 0; index < shtext_golden_row_count; index++) {
        const shtext_golden_row *row = &shtext_golden_rows[index];
        shtext_kit_asked asked = {row->words, core_str_from_cstr(row->input), budget, room};
        shtext_kit_run(&asked, &g_said);
        CHECK(test, !g_said.over);
        CHECK_EQ_STR(test, g_said.answer == SHTEXT_DONE ? row->words : "not done", row->words);
        CHECK_EQ_STR(test, g_said.exit_code == 0 ? row->words : "nonzero exit", row->words);
        CHECK_EQ_STR(test, strcmp(g_said.output, row->output) == 0 ? row->words : "another output", row->words);
        CHECK_EQ_STR(test, g_said.output, row->output);
        if (!is_inplace(row->words)) CHECK_EQ_STR(test, g_said.errors, "");
    }
}

static void t_every_line_answers_like_the_real_programs(ctest_t *test) {
    compare(test, WHOLE, SHTEXT_KIT_ROOM);
}

static void t_small_pieces_give_the_same_answers(ctest_t *test) {
    compare(test, 1, SHTEXT_KIT_ROOM);
    compare(test, 7, 3);
    compare(test, WHOLE, 1);
}

static void t_sort_n_with_equal_keys_is_the_same_as_the_real_one(ctest_t *test) {
    core_str_t input = core_str_from_cstr("1 b\n01 a\n1 a\n1.0\n");
    CHECK(test, shtext_kit_open());
    shtext_kit_run(&(shtext_kit_asked){"sort\037-n", input, WHOLE, SHTEXT_KIT_ROOM}, &g_said);
    CHECK_EQ_U64(test, g_said.answer, SHTEXT_DONE);
    CHECK_EQ_STR(test, g_said.output, "01 a\n1 a\n1 b\n1.0\n");
    shtext_kit_run(&(shtext_kit_asked){"sort\037-rn", input, WHOLE, SHTEXT_KIT_ROOM}, &g_said);
    CHECK_EQ_U64(test, g_said.answer, SHTEXT_DONE);
    CHECK_EQ_STR(test, g_said.output, "1.0\n1 b\n1 a\n01 a\n");
    shtext_kit_run(&(shtext_kit_asked){"sort\037-nu", input, WHOLE, SHTEXT_KIT_ROOM}, &g_said);
    CHECK_EQ_U64(test, g_said.answer, SHTEXT_DONE);
    CHECK_EQ_STR(test, g_said.output, "1 b\n");
}

CTEST_SUITE(
    "shtext_golden",
    {"every_line_answers_like_the_real_programs", t_every_line_answers_like_the_real_programs},
    {"small_pieces_give_the_same_answers", t_small_pieces_give_the_same_answers},
    {"sort_n_with_equal_keys_is_the_same_as_the_real_one", t_sort_n_with_equal_keys_is_the_same_as_the_real_one}
)
