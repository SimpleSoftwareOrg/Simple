#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/landproof/tests/landproof_kit.h"

enum { FIRST = LANDPROOF_KIT_NUMBER, LATER = 71, LAST = 72 };

static landproof_kit g_kit;

static void expect(ctest_t *test, landproof_result result, uint64_t stands, bool differs) {
    CHECK_EQ_U64(test, landproof_kit_judge(&g_kit), result);
    CHECK_EQ_U64(test, g_kit.view.stands, stands);
    CHECK_EQ_U64(test, g_kit.view.differs, differs);
}

static void judge_red(ctest_t *test, uint64_t number, uint64_t stands, bool differs) {
    landproof_kit_answer(&g_kit, number);
    landproof_kit_red(&g_kit, 1);
    expect(test, LANDPROOF_RED, stands, differs);
}

static void t_a_repeat_does_not_turn_red_into_green(ctest_t *test) {
    landproof_kit_begin(&g_kit);
    judge_red(test, FIRST, FIRST, false);
    landproof_kit_answer(&g_kit, LATER);
    expect(test, LANDPROOF_RED, FIRST, true);
    CHECK_EQ_U64(test, landproof_kit_lands(&g_kit), false);
    g_kit.answer.level = BUILDASK_REHEARSAL;
    expect(test, LANDPROOF_RED, FIRST, true);
}

static void t_a_later_red_after_a_green_is_red(ctest_t *test) {
    landproof_kit_begin(&g_kit);
    expect(test, LANDPROOF_GREEN, FIRST, false);
    judge_red(test, LATER, LATER, true);
    landproof_kit_answer(&g_kit, FIRST);
    expect(test, LANDPROOF_RED, LATER, true);
    CHECK_EQ_U64(test, g_kit.proof.count, 1);
}

static void t_the_first_green_stays(ctest_t *test) {
    landproof_kit_begin(&g_kit);
    expect(test, LANDPROOF_GREEN, FIRST, false);
    landproof_kit_answer(&g_kit, LATER);
    expect(test, LANDPROOF_GREEN, FIRST, false);
}

static void t_a_repeat_with_another_red_clears_nothing(ctest_t *test) {
    landproof_kit_begin(&g_kit);
    judge_red(test, FIRST, FIRST, false);
    landproof_kit_answer(&g_kit, LATER);
    landproof_kit_red(&g_kit, 1);
    g_kit.answer.reds[0].name = landproof_kit_name(1);
    landproof_kit_line(&g_kit, 1, LANDPROOF_UNSTEADY);
    expect(test, LANDPROOF_RED, FIRST, false);
    landproof_kit_answer(&g_kit, FIRST);
    landproof_kit_red(&g_kit, 1);
    landproof_kit_line(&g_kit, 0, LANDPROOF_UNSTEADY);
    expect(test, LANDPROOF_RED_ALL_CLEARED, FIRST, false);
}

static void t_after_a_cleared_red_a_better_answer_lands(ctest_t *test) {
    landproof_kit_begin(&g_kit);
    landproof_kit_red(&g_kit, 1);
    landproof_kit_line(&g_kit, 0, LANDPROOF_UNSTEADY);
    g_kit.answer.covered = 1;
    expect(test, LANDPROOF_NOT_PROVEN, FIRST, false);
    CHECK_EQ_U64(test, g_kit.view.reason, BUILDASK_NOT_COVERED);
    landproof_kit_answer(&g_kit, LATER);
    expect(test, LANDPROOF_RED_ALL_CLEARED, FIRST, false);
    judge_red(test, LAST, LAST, false);
    landproof_kit_answer(&g_kit, LATER);
    expect(test, LANDPROOF_RED, LAST, true);
}

static void t_a_red_cleared_at_a_lower_level_gives_way_to_a_better_answer(ctest_t *test) {
    landproof_kit_begin(&g_kit);
    landproof_kit_red(&g_kit, 1);
    landproof_kit_line(&g_kit, 0, LANDPROOF_UNSTEADY);
    g_kit.answer.level = BUILDASK_REHEARSAL;
    expect(test, LANDPROOF_LOWER_LEVEL, FIRST, false);
    CHECK_EQ_U64(test, landproof_kit_lands(&g_kit), false);
    landproof_kit_answer(&g_kit, LATER);
    expect(test, LANDPROOF_RED_ALL_CLEARED, FIRST, false);
    CHECK_EQ_U64(test, landproof_kit_lands(&g_kit), true);
}

static void t_what_is_no_real_answer_keeps_the_first(ctest_t *test) {
    landproof_kit_begin(&g_kit);
    judge_red(test, FIRST, FIRST, false);
    landproof_kit_answer(&g_kit, LATER);
    g_kit.answer.verdict = BUILDASK_MACHINE_FAULT;
    expect(test, LANDPROOF_MACHINE_FAULT, FIRST, false);
    g_kit.answer.verdict = BUILDASK_NOT_PROVEN;
    expect(test, LANDPROOF_NOT_PROVEN, FIRST, false);
    g_kit.ask.answer = NULL;
    expect(test, LANDPROOF_MISSING, FIRST, false);
    landproof_kit_answer(&g_kit, LATER);
    expect(test, LANDPROOF_RED, FIRST, true);
}

static void fill(ctest_t *test) {
    landproof_kit_begin(&g_kit);
    for (uint64_t variant = 0; variant < LANDPROOF_ROWS; variant++) {
        landproof_kit_question(&g_kit, variant);
        landproof_kit_order(&g_kit);
        judge_red(test, FIRST + variant, FIRST + variant, false);
        CHECK_EQ_U64(test, g_kit.view.dropped, false);
    }
}

static void t_a_full_table_drops_the_oldest_row_and_says_so(ctest_t *test) {
    landquestion_digest oldest;
    fill(test);
    oldest = g_kit.proof.rows[0].question;
    judge_red(test, FIRST + LANDPROOF_ROWS - 1, FIRST + LANDPROOF_ROWS - 1, false);
    CHECK_EQ_U64(test, g_kit.view.dropped, false);
    landproof_kit_question(&g_kit, LANDPROOF_ROWS);
    landproof_kit_order(&g_kit);
    judge_red(test, LAST, LAST, false);
    CHECK_EQ_U64(test, g_kit.view.dropped, true);
    CHECK_EQ_U64(test, memcmp(&g_kit.view.dropped_question, &oldest, sizeof oldest), 0);
    CHECK_EQ_U64(test, g_kit.proof.count, LANDPROOF_ROWS);
    landproof_kit_question(&g_kit, 1);
    landproof_kit_order(&g_kit);
    landproof_kit_answer(&g_kit, LAST);
    expect(test, LANDPROOF_RED, FIRST + 1, true);
    CHECK_EQ_U64(test, g_kit.view.dropped, false);
    landproof_kit_question(&g_kit, 0);
    landproof_kit_order(&g_kit);
    landproof_kit_answer(&g_kit, LAST);
    expect(test, LANDPROOF_GREEN, LAST, false);
    CHECK_EQ_U64(test, g_kit.view.dropped, true);
}

CTEST_SUITE("landproof_first", {"a_repeat_does_not_turn_red_into_green", t_a_repeat_does_not_turn_red_into_green},
            {"a_later_red_after_a_green_is_red", t_a_later_red_after_a_green_is_red}, {"the_first_green_stays", t_the_first_green_stays},
            {"a_repeat_with_another_red_clears_nothing", t_a_repeat_with_another_red_clears_nothing},
            {"after_a_cleared_red_a_better_answer_lands", t_after_a_cleared_red_a_better_answer_lands},
            {"a_red_cleared_at_a_lower_level_gives_way_to_a_better_answer", t_a_red_cleared_at_a_lower_level_gives_way_to_a_better_answer},
            {"what_is_no_real_answer_keeps_the_first", t_what_is_no_real_answer_keeps_the_first},
            {"a_full_table_drops_the_oldest_row_and_says_so", t_a_full_table_drops_the_oldest_row_and_says_so})
