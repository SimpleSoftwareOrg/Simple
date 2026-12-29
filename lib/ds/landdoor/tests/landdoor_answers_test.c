#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/landdoor/landdoor.h"
#include "lib/ds/landdoor/tests/landdoor_kit.h"

enum { ONE = 1, TWO = 2, THREE = 3, FIRST = 200, SECOND = 300, THIRD = 400 };

static landdoor g_door;

static void t_a_fresh_green_answer_opens(ctest_t *test) {
    CHECK(test, landdoor_kit_open(&g_door));
    CHECK_EQ_U64(test, landdoor_kit_withdraw(&g_door, ONE, FIRST), LANDDOOR_APPLIED);
    CHECK_EQ_U64(test, landdoor_kit_way(&g_door), LANDDOOR_SHUT);
    CHECK_EQ_U64(test, landdoor_kit_rebuilt(&g_door, ONE, true, true), LANDDOOR_APPLIED);
    CHECK_EQ_U64(test, landdoor_kit_way(&g_door), LANDDOOR_OPEN);
}

static void t_an_old_or_red_answer_does_not_open(ctest_t *test) {
    CHECK(test, landdoor_kit_open(&g_door));
    (void)landdoor_kit_withdraw(&g_door, ONE, FIRST);
    CHECK_EQ_U64(test, landdoor_kit_rebuilt(&g_door, ONE, false, true), LANDDOOR_NOT_FRESH);
    CHECK_EQ_U64(test, landdoor_kit_rebuilt(&g_door, ONE, true, false), LANDDOOR_NOT_GREEN);
    CHECK_EQ_U64(test, landdoor_kit_way(&g_door), LANDDOOR_SHUT);
}

static void t_the_answer_to_another_question_does_not_open(ctest_t *test) {
    CHECK(test, landdoor_kit_open(&g_door));
    (void)landdoor_kit_withdraw(&g_door, ONE, FIRST);
    CHECK_EQ_U64(test, landdoor_kit_rebuilt(&g_door, TWO, true, true), LANDDOOR_NO_SUCH_ANSWER);
    CHECK_EQ_U64(test, landdoor_kit_way(&g_door), LANDDOOR_SHUT);
}

static void t_every_withdrawn_answer_is_built_again(ctest_t *test) {
    CHECK(test, landdoor_kit_open(&g_door));
    (void)landdoor_kit_withdraw(&g_door, ONE, FIRST);
    (void)landdoor_kit_withdraw(&g_door, TWO, SECOND);
    (void)landdoor_kit_withdraw(&g_door, THREE, THIRD);
    CHECK_EQ_U64(test, landdoor_kit_rebuilt(&g_door, ONE, true, true), LANDDOOR_APPLIED);
    CHECK_EQ_U64(test, g_door.count, 2);
    CHECK_EQ_U64(test, g_door.answers[0].since_s, SECOND);
    CHECK_EQ_U64(test, g_door.answers[1].since_s, THIRD);
    CHECK_EQ_U64(test, landdoor_kit_held(&g_door, LANDDOOR_ANSWER_WITHDRAWN).since_s, FIRST);
    CHECK_EQ_U64(test, landdoor_kit_rebuilt(&g_door, THREE, true, true), LANDDOOR_APPLIED);
    CHECK_EQ_U64(test, landdoor_kit_way(&g_door), LANDDOOR_SHUT);
    CHECK_EQ_U64(test, landdoor_kit_rebuilt(&g_door, TWO, true, true), LANDDOOR_APPLIED);
    CHECK_EQ_U64(test, landdoor_kit_way(&g_door), LANDDOOR_OPEN);
}

static void t_a_person_opens_all_withdrawn_answers(ctest_t *test) {
    CHECK(test, landdoor_kit_open(&g_door));
    (void)landdoor_kit_withdraw(&g_door, ONE, FIRST);
    (void)landdoor_kit_withdraw(&g_door, TWO, SECOND);
    CHECK_EQ_U64(test, landdoor_kit_person(&g_door, LANDDOOR_ANSWER_WITHDRAWN), LANDDOOR_APPLIED);
    CHECK_EQ_U64(test, landdoor_kit_way(&g_door), LANDDOOR_OPEN);
    CHECK_EQ_U64(test, landdoor_kit_withdraw(&g_door, ONE, THIRD), LANDDOOR_APPLIED);
    CHECK_EQ_U64(test, landdoor_kit_held(&g_door, LANDDOOR_ANSWER_WITHDRAWN).since_s, THIRD);
    CHECK_EQ_U64(test, landdoor_kit_rebuilt(&g_door, ONE, true, true), LANDDOOR_APPLIED);
    CHECK_EQ_U64(test, landdoor_kit_way(&g_door), LANDDOOR_OPEN);
}

static void fill(ctest_t *test) {
    CHECK(test, landdoor_kit_open(&g_door));
    for (uint32_t number = 0; number < LANDDOOR_ANSWERS; number++) {
        CHECK_EQ_U64(test, landdoor_kit_withdraw(&g_door, number, FIRST), LANDDOOR_APPLIED);
    }
}

static void rebuild_all(ctest_t *test) {
    for (uint32_t number = 0; number < LANDDOOR_ANSWERS; number++) {
        CHECK_EQ_U64(test, landdoor_kit_rebuilt(&g_door, number, true, true), LANDDOOR_APPLIED);
    }
}

static void t_a_full_list_is_opened_by_the_machine(ctest_t *test) {
    fill(test);
    rebuild_all(test);
    CHECK_EQ_U64(test, landdoor_kit_way(&g_door), LANDDOOR_OPEN);
}

static void t_one_answer_too_many_waits_for_a_person(ctest_t *test) {
    fill(test);
    CHECK_EQ_U64(test, landdoor_kit_withdraw(&g_door, LANDDOOR_ANSWERS, SECOND), LANDDOOR_APPLIED);
    CHECK_EQ_U64(test, landdoor_kit_withdraw(&g_door, LANDDOOR_ANSWERS, SECOND), LANDDOOR_ALREADY_SO);
    rebuild_all(test);
    CHECK_EQ_U64(test, landdoor_kit_way(&g_door), LANDDOOR_SHUT);
    CHECK_EQ_U64(test, landdoor_kit_person(&g_door, LANDDOOR_ANSWER_WITHDRAWN), LANDDOOR_APPLIED);
    CHECK_EQ_U64(test, landdoor_kit_way(&g_door), LANDDOOR_OPEN);
    (void)landdoor_kit_withdraw(&g_door, ONE, THIRD);
    (void)landdoor_kit_rebuilt(&g_door, ONE, true, true);
    CHECK_EQ_U64(test, landdoor_kit_way(&g_door), LANDDOOR_OPEN);
}

CTEST_SUITE("landdoor_answers",
            {"a_fresh_green_answer_opens", t_a_fresh_green_answer_opens},
            {"an_old_or_red_answer_does_not_open", t_an_old_or_red_answer_does_not_open},
            {"the_answer_to_another_question_does_not_open", t_the_answer_to_another_question_does_not_open},
            {"every_withdrawn_answer_is_built_again", t_every_withdrawn_answer_is_built_again},
            {"a_person_opens_all_withdrawn_answers", t_a_person_opens_all_withdrawn_answers},
            {"a_full_list_is_opened_by_the_machine", t_a_full_list_is_opened_by_the_machine},
            {"one_answer_too_many_waits_for_a_person", t_one_answer_too_many_waits_for_a_person})
