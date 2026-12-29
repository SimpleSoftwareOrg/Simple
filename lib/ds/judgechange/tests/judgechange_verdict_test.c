#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/judgechange/judgechange.h"
#include "lib/ds/judgechange/tests/judgechange_kit.h"

enum { THIN = 5, FULL = 3, SAID_NOTHING = 3 };

typedef struct seen_row {
    uint32_t required;
    uint32_t seen;
} seen_row;

static judgechange_kit g_kit;

static void lands(ctest_t *test) {
    judgechange_answer answer = judgechange_look(&g_kit.question);
    CHECK_EQ_U64(test, answer.state, JUDGECHANGE_LANDS);
    CHECK_EQ_U64(test, answer.changed, JUDGECHANGE_GATE);
    CHECK_EQ_U64(test, answer.missing, 0);
}

static void lacks(ctest_t *test, judgechange_lack lack) {
    judgechange_answer answer = judgechange_look(&g_kit.question);
    CHECK_EQ_U64(test, answer.state, JUDGECHANGE_MISSING);
    CHECK_EQ_U64(test, answer.changed, JUDGECHANGE_GATE);
    CHECK_EQ_U64(test, answer.missing, lack);
}

static judgechange_verdict *begin_with_old_last(void) {
    judgechange_kit_begin(&g_kit);
    (void)judgechange_kit_new(&g_kit);
    return judgechange_kit_old(&g_kit);
}

static judgechange_verdict *begin_with_new_last(void) {
    judgechange_kit_begin(&g_kit);
    (void)judgechange_kit_old(&g_kit);
    return judgechange_kit_new(&g_kit);
}

static void saw(judgechange_verdict *verdict, const seen_row *row) {
    verdict->required = row->required;
    verdict->seen = row->seen;
}

static void t_fewer_checks_than_required_is_no_verdict(ctest_t *test) {
    static const seen_row thin[THIN] = {{40, 39}, {40, 0}, {0, 0}, {0, 5}, {UINT32_MAX, UINT32_MAX - 1}};
    for (uint32_t index = 0; index < THIN; index++) {
        saw(begin_with_old_last(), &thin[index]);
        lacks(test, JUDGECHANGE_ASK_OLD);
        saw(begin_with_new_last(), &thin[index]);
        lacks(test, JUDGECHANGE_ASK_NEW);
    }
}

static void t_as_many_checks_as_required_are_enough(ctest_t *test) {
    static const seen_row full[FULL] = {{40, 40}, {40, 41}, {1, 1}};
    for (uint32_t index = 0; index < FULL; index++) {
        saw(begin_with_old_last(), &full[index]);
        lands(test);
        saw(begin_with_new_last(), &full[index]);
        lands(test);
    }
}

static void t_a_red_with_fewer_checks_is_no_verdict_either(ctest_t *test) {
    judgechange_verdict *old = begin_with_old_last();
    old->said = JUDGECHANGE_RED;
    old->seen--;
    lacks(test, JUDGECHANGE_ASK_OLD);
    (void)judgechange_kit_old(&g_kit);
    lands(test);
}

static void t_a_red_judge_stops_the_change(ctest_t *test) {
    begin_with_old_last()->said = JUDGECHANGE_RED;
    lacks(test, JUDGECHANGE_OLD_IS_RED);
    begin_with_new_last()->said = JUDGECHANGE_RED;
    lacks(test, JUDGECHANGE_NEW_IS_RED);
}

static void t_a_green_does_not_wipe_out_a_red(ctest_t *test) {
    begin_with_old_last()->said = JUDGECHANGE_RED;
    (void)judgechange_kit_old(&g_kit);
    lacks(test, JUDGECHANGE_OLD_IS_RED);
    begin_with_old_last();
    judgechange_kit_old(&g_kit)->said = JUDGECHANGE_RED;
    lacks(test, JUDGECHANGE_OLD_IS_RED);
}

static void t_a_machine_that_failed_said_nothing(ctest_t *test) {
    static const judgechange_said nothing[SAID_NOTHING] = {JUDGECHANGE_NO_WORD, JUDGECHANGE_MACHINE_FAILED, (judgechange_said)4};
    for (uint32_t index = 0; index < SAID_NOTHING; index++) {
        begin_with_old_last()->said = nothing[index];
        lacks(test, JUDGECHANGE_ASK_OLD);
    }
}

static void t_sixty_four_verdicts_are_read(ctest_t *test) {
    judgechange_answer answer;
    judgechange_kit_begin(&g_kit);
    for (uint32_t index = 1; index < JUDGECHANGE_VERDICTS; index++) (void)judgechange_kit_new(&g_kit);
    (void)judgechange_kit_old(&g_kit);
    CHECK_EQ_U64(test, g_kit.question.verdict_count, 64);
    lands(test);
    (void)judgechange_kit_old(&g_kit);
    answer = judgechange_look(&g_kit.question);
    CHECK_EQ_U64(test, answer.state, JUDGECHANGE_NO_QUESTION);
    CHECK_EQ_U64(test, answer.changed, JUDGECHANGE_GATE);
    CHECK_EQ_U64(test, answer.missing, 0);
}

CTEST_SUITE("judgechange_verdict",
            {"fewer_checks_than_required_is_no_verdict", t_fewer_checks_than_required_is_no_verdict},
            {"as_many_checks_as_required_are_enough", t_as_many_checks_as_required_are_enough},
            {"a_red_with_fewer_checks_is_no_verdict_either", t_a_red_with_fewer_checks_is_no_verdict_either},
            {"a_red_judge_stops_the_change", t_a_red_judge_stops_the_change},
            {"a_green_does_not_wipe_out_a_red", t_a_green_does_not_wipe_out_a_red},
            {"a_machine_that_failed_said_nothing", t_a_machine_that_failed_said_nothing},
            {"sixty_four_verdicts_are_read", t_sixty_four_verdicts_are_read})
