#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/relclass/relclass.h"
#include "lib/ds/relclass/tests/relclass_kit.h"

static relclass_kit g_kit;

static void gives(ctest_t *test, relclass_letter letter, uint32_t reasons) {
    relclass_answer answer = relclass_judge(&g_kit.facts);
    CHECK_EQ_U64(test, answer.letter, letter);
    CHECK_EQ_U64(test, answer.reasons, reasons);
    CHECK(test, !answer.decides);
}

static void with_state(relclass_state state) {
    relclass_kit_fill(&g_kit);
    g_kit.facts.state = state;
}

static void with_handler(relclass_state state, uint64_t ran, uint64_t same) {
    with_state(state);
    g_kit.handlers[1] = (relclass_handler){ran, same, true};
}

static void with_mark(relclass_state state, uint32_t marks) {
    with_state(state);
    g_kit.folders[1].marks = marks;
}

static void with_kinds(relclass_state state, uint32_t written, uint32_t unread) {
    with_state(state);
    g_kit.facts.kinds = (relclass_kinds){written, unread, true};
}

static void with_result(relclass_state state, relclass_result result) {
    with_state(state);
    g_kit.facts.result = result;
}

static void t_every_changed_path_ran_with_equal_answers(ctest_t *test) {
    with_state(RELCLASS_STATE_NO_SWITCH);
    gives(test, RELCLASS_A, RELCLASS_ALL_EQUAL);
    with_state(RELCLASS_STATE_PROVEN);
    gives(test, RELCLASS_A, RELCLASS_ALL_EQUAL);
    with_state(RELCLASS_STATE_NOT_KNOWN);
    gives(test, RELCLASS_A, RELCLASS_ALL_EQUAL);
    with_state(RELCLASS_STATE_NO_SWITCH);
    g_kit.handlers[0] = (relclass_handler){UINT64_MAX, UINT64_MAX, true};
    g_kit.facts.handlers.count = 1;
    g_kit.facts.handlers.changed = 1;
    gives(test, RELCLASS_A, RELCLASS_ALL_EQUAL);
}

static void t_the_same_program_is_a(ctest_t *test) {
    with_state(RELCLASS_STATE_NO_SWITCH);
    g_kit.facts.after = g_kit.facts.before;
    gives(test, RELCLASS_A, RELCLASS_SAME_PROGRAM);
    g_kit.facts.folders = (relclass_folders){.rows = NULL, .known = true};
    gives(test, RELCLASS_A, RELCLASS_SAME_PROGRAM);
    g_kit.facts.handlers = (relclass_handlers){.rows = NULL};
    g_kit.facts.kinds = (relclass_kinds){.known = false};
    g_kit.facts.result = RELCLASS_RESULT_NONE;
    g_kit.facts.state = RELCLASS_STATE_NOT_KNOWN;
    gives(test, RELCLASS_A, RELCLASS_SAME_PROGRAM);
    with_mark(RELCLASS_STATE_NO_SWITCH, RELCLASS_OUTSIDE);
    g_kit.facts.after = g_kit.facts.before;
    gives(test, RELCLASS_C, RELCLASS_OUTSIDE | RELCLASS_SAME_PROGRAM);
}

static void t_digests_differ_by_any_byte(ctest_t *test) {
    with_state(RELCLASS_STATE_NO_SWITCH);
    g_kit.facts.after = g_kit.facts.before;
    g_kit.facts.after.bytes[RELCLASS_DIGEST_BYTES - 1] = 1;
    gives(test, RELCLASS_A, RELCLASS_ALL_EQUAL);
    g_kit.facts.after.bytes[0] = 0;
    gives(test, RELCLASS_A, RELCLASS_ALL_EQUAL);
}

static void t_a_closed_and_proven_switch_is_b(ctest_t *test) {
    with_handler(RELCLASS_STATE_PROVEN, 0, 0);
    gives(test, RELCLASS_B, RELCLASS_NEVER_RAN | RELCLASS_SWITCH_CLOSED);
    with_result(RELCLASS_STATE_PROVEN, RELCLASS_RESULT_NOT_PROVEN);
    gives(test, RELCLASS_B, RELCLASS_CHECK_NOT_PROVEN | RELCLASS_SWITCH_CLOSED);
    with_kinds(RELCLASS_STATE_PROVEN, 2, 0);
    gives(test, RELCLASS_B, RELCLASS_KIND_NEW | RELCLASS_SWITCH_CLOSED);
    with_state(RELCLASS_STATE_PROVEN);
    g_kit.facts.handlers = (relclass_handlers){.rows = NULL, .known = true};
    gives(test, RELCLASS_B, RELCLASS_NO_HANDLER | RELCLASS_SWITCH_CLOSED);
}

static void t_closed_without_a_proof_is_c(ctest_t *test) {
    with_handler(RELCLASS_STATE_CLOSED, 0, 0);
    gives(test, RELCLASS_C, RELCLASS_NEVER_RAN | RELCLASS_SWITCH_NOT_PROVEN);
    with_handler(RELCLASS_STATE_NO_SWITCH, 0, 0);
    gives(test, RELCLASS_C, RELCLASS_NEVER_RAN);
    with_handler(RELCLASS_STATE_NOT_KNOWN, 0, 0);
    gives(test, RELCLASS_C, RELCLASS_NEVER_RAN | RELCLASS_SWITCH_NOT_KNOWN);
    with_handler((relclass_state)9, 0, 0);
    gives(test, RELCLASS_C, RELCLASS_NEVER_RAN | RELCLASS_SWITCH_NOT_KNOWN);
}

static void t_not_proven_without_a_switch_is_c(ctest_t *test) {
    with_result(RELCLASS_STATE_NO_SWITCH, RELCLASS_RESULT_NOT_PROVEN);
    gives(test, RELCLASS_C, RELCLASS_CHECK_NOT_PROVEN);
}

static void t_changed_answers_are_c(ctest_t *test) {
    with_handler(RELCLASS_STATE_NO_SWITCH, 7, 6);
    gives(test, RELCLASS_C, RELCLASS_ANSWERS_CHANGE);
    with_handler(RELCLASS_STATE_PROVEN, 7, 6);
    gives(test, RELCLASS_C, RELCLASS_ANSWERS_CHANGE | RELCLASS_SWITCH_CLOSED);
    with_handler(RELCLASS_STATE_PROVEN, 6, 7);
    gives(test, RELCLASS_C, RELCLASS_ANSWERS_CHANGE | RELCLASS_SWITCH_CLOSED);
    with_result(RELCLASS_STATE_NO_SWITCH, RELCLASS_RESULT_MAY_NOT_GO);
    g_kit.handlers[0].same = 4;
    gives(test, RELCLASS_C, RELCLASS_ANSWERS_CHANGE | RELCLASS_CHECK_SAYS_NO);
    with_result(RELCLASS_STATE_PROVEN, RELCLASS_RESULT_MAY_NOT_GO);
    gives(test, RELCLASS_C, RELCLASS_CHECK_SAYS_NO | RELCLASS_SWITCH_CLOSED);
}

static void t_money_and_access_are_d(ctest_t *test) {
    static const relclass_reason marks[] = {RELCLASS_SIGN_IN, RELCLASS_RIGHTS, RELCLASS_PAYMENT};
    for (uint32_t index = 0; index < sizeof marks / sizeof marks[0]; index++) {
        with_mark(RELCLASS_STATE_NO_SWITCH, marks[index]);
        gives(test, RELCLASS_D, marks[index]);
    }
    with_mark(RELCLASS_STATE_NO_SWITCH, RELCLASS_OUTSIDE | RELCLASS_SIGN_IN);
    g_kit.folders[0].marks = RELCLASS_PAYMENT;
    gives(test, RELCLASS_D, RELCLASS_SIGN_IN | RELCLASS_PAYMENT | RELCLASS_OUTSIDE);
}

static void t_input_from_outside_and_foreign_code_are_c(ctest_t *test) {
    with_mark(RELCLASS_STATE_NO_SWITCH, RELCLASS_OUTSIDE);
    gives(test, RELCLASS_C, RELCLASS_OUTSIDE);
    with_mark(RELCLASS_STATE_NO_SWITCH, RELCLASS_FOREIGN);
    gives(test, RELCLASS_C, RELCLASS_FOREIGN);
    with_mark(RELCLASS_STATE_PROVEN, RELCLASS_FOREIGN);
    gives(test, RELCLASS_C, RELCLASS_FOREIGN | RELCLASS_SWITCH_CLOSED);
}

static void t_a_step_without_a_way_back_is_d(ctest_t *test) {
    with_kinds(RELCLASS_STATE_NO_SWITCH, 3, 1);
    gives(test, RELCLASS_D, RELCLASS_KIND_UNREAD | RELCLASS_KIND_NEW);
    with_kinds(RELCLASS_STATE_PROVEN, 0, 1);
    gives(test, RELCLASS_D, RELCLASS_KIND_UNREAD | RELCLASS_SWITCH_CLOSED);
    with_kinds(RELCLASS_STATE_NO_SWITCH, 3, 0);
    gives(test, RELCLASS_C, RELCLASS_KIND_NEW);
    with_result(RELCLASS_STATE_NO_SWITCH, RELCLASS_RESULT_NO_WAY_BACK);
    gives(test, RELCLASS_D, RELCLASS_NO_WAY_BACK);
    with_result(RELCLASS_STATE_PROVEN, RELCLASS_RESULT_NO_WAY_BACK);
    gives(test, RELCLASS_D, RELCLASS_NO_WAY_BACK | RELCLASS_SWITCH_CLOSED);
}

static void t_every_reason_is_said_at_once(ctest_t *test) {
    with_result(RELCLASS_STATE_CLOSED, RELCLASS_RESULT_NOT_PROVEN);
    g_kit.facts.before = (relclass_digest){.bytes = {0}};
    g_kit.folders[0].marks = RELCLASS_MARKS_ALL;
    g_kit.folders[1].known = false;
    g_kit.handlers[0] = (relclass_handler){0, 0, true};
    g_kit.handlers[1] = (relclass_handler){7, 6, false};
    g_kit.facts.kinds = (relclass_kinds){1, 1, false};
    gives(test, RELCLASS_D,
          RELCLASS_SIGN_IN | RELCLASS_RIGHTS | RELCLASS_PAYMENT | RELCLASS_OUTSIDE | RELCLASS_FOREIGN | RELCLASS_FOLDERS_NOT_KNOWN |
              RELCLASS_KIND_UNREAD | RELCLASS_KINDS_NOT_KNOWN | RELCLASS_PROGRAM_NOT_KNOWN | RELCLASS_HANDLERS_NOT_KNOWN |
              RELCLASS_KIND_NEW | RELCLASS_NEVER_RAN | RELCLASS_CHECK_NOT_PROVEN | RELCLASS_SWITCH_NOT_PROVEN);
}

CTEST_SUITE("relclass_letter",
            {"every_changed_path_ran_with_equal_answers", t_every_changed_path_ran_with_equal_answers},
            {"the_same_program_is_a", t_the_same_program_is_a},
            {"digests_differ_by_any_byte", t_digests_differ_by_any_byte},
            {"a_closed_and_proven_switch_is_b", t_a_closed_and_proven_switch_is_b},
            {"closed_without_a_proof_is_c", t_closed_without_a_proof_is_c},
            {"not_proven_without_a_switch_is_c", t_not_proven_without_a_switch_is_c},
            {"changed_answers_are_c", t_changed_answers_are_c},
            {"money_and_access_are_d", t_money_and_access_are_d},
            {"input_from_outside_and_foreign_code_are_c", t_input_from_outside_and_foreign_code_are_c},
            {"a_step_without_a_way_back_is_d", t_a_step_without_a_way_back_is_d},
            {"every_reason_is_said_at_once", t_every_reason_is_said_at_once})
