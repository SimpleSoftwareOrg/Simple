#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/landdoor/landdoor.h"
#include "lib/ds/landdoor/tests/landdoor_kit.h"

enum { ONE = 1, TWO = 2, FIRST = 200, SECOND = 300, NO_KIND = 200 };

static landdoor g_door;
static landdoor g_before;

static void refused(ctest_t *test, landdoor_rc answer, landdoor_rc wanted) {
    CHECK_EQ_U64(test, answer, wanted);
    CHECK_EQ_MEM(test, &g_door, sizeof g_door, &g_before, sizeof g_before);
}

static void remember(void) {
    memcpy(&g_before, &g_door, sizeof g_before);
}

static void t_a_fact_without_a_kind(ctest_t *test) {
    CHECK(test, landdoor_kit_open(&g_door));
    remember();
    refused(test, landdoor_apply(&g_door, &(landdoor_fact){.reason = LANDDOOR_STOPPED}), LANDDOOR_UNKNOWN_FACT);
    refused(test, landdoor_apply(&g_door, &(landdoor_fact){.kind = (landdoor_kind)NO_KIND, .reason = LANDDOOR_STOPPED}), LANDDOOR_UNKNOWN_FACT);
}

static void t_a_fact_without_a_reason(ctest_t *test) {
    CHECK(test, landdoor_kit_open(&g_door));
    remember();
    for (uint32_t kind = LANDDOOR_BEGAN; kind <= LANDDOOR_PERSON_OPENED; kind++) {
        landdoor_fact fact = {.kind = (landdoor_kind)kind};
        refused(test, landdoor_apply(&g_door, &fact), LANDDOOR_UNKNOWN_REASON);
        fact.reason = (landdoor_reason)LANDDOOR_ROWS;
        refused(test, landdoor_apply(&g_door, &fact), LANDDOOR_UNKNOWN_REASON);
    }
}

static void t_the_same_start_twice(ctest_t *test) {
    CHECK(test, landdoor_kit_open(&g_door));
    CHECK_EQ_U64(test, landdoor_kit_start(&g_door, FIRST), LANDDOOR_APPLIED);
    remember();
    refused(test, landdoor_kit_start(&g_door, FIRST), LANDDOOR_ALREADY_SO);
}

static void t_the_same_reason_twice(ctest_t *test) {
    CHECK(test, landdoor_kit_open(&g_door));
    for (uint32_t reason = LANDDOOR_OTHER_WRITER; reason < LANDDOOR_ROWS; reason++) {
        CHECK_EQ_U64(test, landdoor_kit_begin(&g_door, (landdoor_reason)reason, FIRST), LANDDOOR_APPLIED);
        remember();
        refused(test, landdoor_kit_begin(&g_door, (landdoor_reason)reason, FIRST), LANDDOOR_ALREADY_SO);
        refused(test, landdoor_kit_begin(&g_door, (landdoor_reason)reason, SECOND), LANDDOOR_ALREADY_SO);
    }
}

static void t_the_same_opening_twice(ctest_t *test) {
    CHECK(test, landdoor_kit_open(&g_door));
    remember();
    refused(test, landdoor_kit_gone(&g_door, LANDDOOR_OTHER_WRITER), LANDDOOR_DOES_NOT_HOLD);
    refused(test, landdoor_kit_gone(&g_door, LANDDOOR_ONE_COPY), LANDDOOR_DOES_NOT_HOLD);
    refused(test, landdoor_kit_gone(&g_door, LANDDOOR_OLD_NUMBER), LANDDOOR_DOES_NOT_HOLD);
    refused(test, landdoor_kit_gone(&g_door, LANDDOOR_GOOD_BEHIND), LANDDOOR_DOES_NOT_HOLD);
    refused(test, landdoor_kit_person(&g_door, LANDDOOR_STOPPED), LANDDOOR_DOES_NOT_HOLD);
    refused(test, landdoor_kit_person(&g_door, LANDDOOR_WRONG_TREE), LANDDOOR_DOES_NOT_HOLD);
    refused(test, landdoor_kit_person(&g_door, LANDDOOR_ANSWER_WITHDRAWN), LANDDOOR_DOES_NOT_HOLD);
}

static void t_the_machine_opens_neither_stop_nor_wrong_tree(ctest_t *test) {
    CHECK(test, landdoor_kit_open(&g_door));
    (void)landdoor_kit_begin(&g_door, LANDDOOR_STOPPED, FIRST);
    (void)landdoor_kit_begin(&g_door, LANDDOOR_WRONG_TREE, FIRST);
    remember();
    refused(test, landdoor_kit_gone(&g_door, LANDDOOR_STOPPED), LANDDOOR_ONLY_A_PERSON);
    refused(test, landdoor_kit_gone(&g_door, LANDDOOR_WRONG_TREE), LANDDOOR_ONLY_A_PERSON);
}

static void t_a_person_does_not_open_while_the_cause_is_there(ctest_t *test) {
    static const landdoor_reason reasons[] = {LANDDOOR_OTHER_WRITER, LANDDOOR_OLD_NUMBER, LANDDOOR_ONE_COPY, LANDDOOR_GOOD_BEHIND};
    CHECK(test, landdoor_kit_open(&g_door));
    for (uint32_t index = 0; index < sizeof reasons / sizeof reasons[0]; index++) {
        (void)landdoor_kit_begin(&g_door, reasons[index], FIRST);
        remember();
        refused(test, landdoor_kit_person(&g_door, reasons[index]), LANDDOOR_NOT_FOR_A_PERSON);
    }
}

static void t_a_withdrawn_answer_needs_the_same_question_fresh_and_green(ctest_t *test) {
    CHECK(test, landdoor_kit_open(&g_door));
    (void)landdoor_kit_withdraw(&g_door, ONE, FIRST);
    remember();
    refused(test, landdoor_kit_rebuilt(&g_door, TWO, true, true), LANDDOOR_NO_SUCH_ANSWER);
    refused(test, landdoor_kit_rebuilt(&g_door, ONE, false, true), LANDDOOR_NOT_FRESH);
    refused(test, landdoor_kit_rebuilt(&g_door, ONE, true, false), LANDDOOR_NOT_GREEN);
    refused(test, landdoor_kit_withdraw(&g_door, ONE, SECOND), LANDDOOR_ALREADY_SO);
    CHECK_EQ_U64(test, landdoor_kit_rebuilt(&g_door, ONE, true, true), LANDDOOR_APPLIED);
    remember();
    refused(test, landdoor_kit_rebuilt(&g_door, ONE, true, true), LANDDOOR_NO_SUCH_ANSWER);
}

CTEST_SUITE("landdoor_refusal",
            {"a_fact_without_a_kind", t_a_fact_without_a_kind},
            {"a_fact_without_a_reason", t_a_fact_without_a_reason},
            {"the_same_start_twice", t_the_same_start_twice},
            {"the_same_reason_twice", t_the_same_reason_twice},
            {"the_same_opening_twice", t_the_same_opening_twice},
            {"the_machine_opens_neither_stop_nor_wrong_tree", t_the_machine_opens_neither_stop_nor_wrong_tree},
            {"a_person_does_not_open_while_the_cause_is_there", t_a_person_does_not_open_while_the_cause_is_there},
            {"a_withdrawn_answer_needs_the_same_question_fresh_and_green", t_a_withdrawn_answer_needs_the_same_question_fresh_and_green})
