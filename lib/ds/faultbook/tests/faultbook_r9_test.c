#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/faultbook/faultbook.h"
#include "lib/ds/faultbook/tests/faultbook_kit.h"

enum { FIRST = 1, SECOND = 2, UNKNOWN = 9, TODAY = FAULTBOOK_KIT_TODAY, END = FAULTBOOK_KIT_END };
enum { KIND = FAULTBOOK_KIT_KIND, CHECK = FAULTBOOK_KIT_CHECK, OTHER = FAULTBOOK_KIT_OTHER_CHECK, YES = FAULTBOOK_KIT_ANSWER_YES };

static faultbook g_book;

static void begin(void) {
    memset(&g_book, 0, sizeof g_book);
    faultbook_kit_repair(&g_book, FIRST, KIND, CHECK);
}

static void t_a_repair_alone_does_not_close_a_fault(ctest_t *test) {
    begin();
    CHECK_EQ_U64(test, faultbook_find(&g_book, FIRST)->answer, FAULTBOOK_NEW_CHECK);
    CHECK_EQ_U64(test, faultbook_may_close(&g_book, FIRST, TODAY), FAULTBOOK_NOT_PROVEN);
    CHECK_EQ_U64(test, faultbook_kit_close(&g_book, FIRST, TODAY), FAULTBOOK_NOT_PROVEN);
    CHECK_EQ_U64(test, faultbook_find(&g_book, FIRST)->how, FAULTBOOK_STANDS_OPEN);
    CHECK_EQ_U64(test, g_book.held, 1);
}

static void t_a_proven_control_closes_a_fault(ctest_t *test) {
    begin();
    CHECK_EQ_U64(test, faultbook_kit_prove(&g_book, FIRST, CHECK), FAULTBOOK_YES);
    CHECK_EQ_U64(test, faultbook_find(&g_book, FIRST)->how, FAULTBOOK_STANDS_OPEN);
    CHECK_EQ_U64(test, faultbook_may_close(&g_book, FIRST, TODAY), FAULTBOOK_YES);
    CHECK_EQ_U64(test, faultbook_kit_close(&g_book, FIRST, TODAY), FAULTBOOK_YES);
    CHECK_EQ_U64(test, faultbook_find(&g_book, FIRST)->how, FAULTBOOK_BY_CONTROL);
    CHECK_EQ_U64(test, faultbook_find(&g_book, FIRST)->closed_day, TODAY);
    CHECK_EQ_U64(test, g_book.held, 0);
    CHECK_EQ_U64(test, faultbook_may_close(&g_book, FIRST, TODAY), FAULTBOOK_ALREADY_CLOSED);
}

static void t_an_exception_without_a_yes_or_without_an_end_is_refused(ctest_t *test) {
    begin();
    CHECK_EQ_U64(test, faultbook_kit_excuse(&g_book, FIRST, 0, END), FAULTBOOK_NO_YES);
    CHECK_EQ_U64(test, faultbook_kit_excuse(&g_book, FIRST, YES, 0), FAULTBOOK_NO_END);
    CHECK_EQ_U64(test, faultbook_kit_excuse(&g_book, FIRST, YES, TODAY - 1), FAULTBOOK_ENDED);
    CHECK_EQ_U64(test, faultbook_kit_excuse(&g_book, FIRST, YES, TODAY), FAULTBOOK_ENDED);
    CHECK_EQ_U64(test, faultbook_may_close(&g_book, FIRST, TODAY), FAULTBOOK_NOT_PROVEN);
    CHECK_EQ_U64(test, faultbook_kit_excuse(&g_book, FIRST, YES, TODAY + 1), FAULTBOOK_YES);
    CHECK_EQ_U64(test, faultbook_may_close(&g_book, FIRST, TODAY), FAULTBOOK_YES);
}

static void t_the_day_an_exception_ends_the_fault_is_open_again(ctest_t *test) {
    begin();
    faultbook_kit_excuse(&g_book, FIRST, YES, END);
    CHECK_EQ_U64(test, faultbook_kit_close(&g_book, FIRST, TODAY), FAULTBOOK_YES);
    CHECK_EQ_U64(test, faultbook_find(&g_book, FIRST)->how, FAULTBOOK_BY_EXCEPTION);
    CHECK(test, !faultbook_is_open(faultbook_find(&g_book, FIRST), END - 1));
    CHECK(test, faultbook_ended(&g_book, END - 1) == NULL);
    CHECK_EQ_U64(test, faultbook_may_close(&g_book, FIRST, END - 1), FAULTBOOK_ALREADY_CLOSED);
    CHECK_EQ_U64(test, faultbook_kit_again(&g_book, FIRST, END - 1), FAULTBOOK_ALREADY_CLOSED);
    CHECK(test, faultbook_is_open(faultbook_find(&g_book, FIRST), END));
    CHECK(test, faultbook_ended(&g_book, END) == faultbook_find(&g_book, FIRST));
    CHECK_EQ_U64(test, faultbook_may_close(&g_book, FIRST, END), FAULTBOOK_ENDED);
    CHECK_EQ_U64(test, faultbook_kit_again(&g_book, FIRST, END), FAULTBOOK_YES);
    CHECK_EQ_U64(test, faultbook_find(&g_book, FIRST)->how, FAULTBOOK_STANDS_OPEN);
    CHECK_EQ_U64(test, faultbook_find(&g_book, FIRST)->closed_day, 0);
    CHECK(test, faultbook_ended(&g_book, END) == NULL);
    CHECK_EQ_U64(test, faultbook_kit_close(&g_book, FIRST, END), FAULTBOOK_ENDED);
    CHECK_EQ_U64(test, faultbook_kit_again(&g_book, FIRST, END), FAULTBOOK_STILL_OPEN);
    CHECK_EQ_U64(test, g_book.held, 1);
}

static void t_an_exception_that_ended_before_the_asking_closes_nothing(ctest_t *test) {
    begin();
    faultbook_kit_excuse(&g_book, FIRST, YES, END);
    CHECK_EQ_U64(test, faultbook_kit_close(&g_book, FIRST, END), FAULTBOOK_ENDED);
    CHECK_EQ_U64(test, faultbook_kit_close(&g_book, FIRST, END - 1), FAULTBOOK_YES);
}

static void t_a_newer_exception_moves_the_end(ctest_t *test) {
    begin();
    faultbook_kit_excuse(&g_book, FIRST, YES, END);
    faultbook_kit_close(&g_book, FIRST, TODAY);
    CHECK_EQ_U64(test, faultbook_kit_excuse(&g_book, FIRST, YES + 1, END + 1), FAULTBOOK_YES);
    CHECK_EQ_U64(test, faultbook_find(&g_book, FIRST)->yes, YES + 1);
    CHECK(test, faultbook_ended(&g_book, END) == NULL);
    CHECK(test, faultbook_ended(&g_book, END + 1) != NULL);
}

static void t_a_control_proven_during_an_exception_keeps_the_fault_closed(ctest_t *test) {
    begin();
    faultbook_kit_excuse(&g_book, FIRST, YES, END);
    faultbook_kit_close(&g_book, FIRST, TODAY);
    CHECK_EQ_U64(test, g_book.held, 1);
    CHECK_EQ_U64(test, faultbook_kit_prove(&g_book, FIRST, CHECK), FAULTBOOK_YES);
    CHECK_EQ_U64(test, faultbook_find(&g_book, FIRST)->how, FAULTBOOK_BY_CONTROL);
    CHECK_EQ_U64(test, g_book.held, 0);
    CHECK(test, faultbook_ended(&g_book, END) == NULL);
    CHECK_EQ_U64(test, faultbook_kit_again(&g_book, FIRST, END), FAULTBOOK_ALREADY_CLOSED);
}

static void t_a_proven_control_counts_after_the_exception_has_ended(ctest_t *test) {
    begin();
    faultbook_kit_excuse(&g_book, FIRST, YES, END);
    faultbook_kit_prove(&g_book, FIRST, CHECK);
    CHECK_EQ_U64(test, faultbook_kit_close(&g_book, FIRST, END), FAULTBOOK_YES);
    CHECK_EQ_U64(test, faultbook_find(&g_book, FIRST)->how, FAULTBOOK_BY_CONTROL);
}

static void t_a_proof_belongs_to_the_answer_that_was_chosen(ctest_t *test) {
    begin();
    CHECK_EQ_U64(test, faultbook_kit_prove(&g_book, FIRST, OTHER), FAULTBOOK_OTHER_CHECK);
    CHECK_EQ_U64(test, faultbook_kit_prove(&g_book, FIRST, 0), FAULTBOOK_OTHER_CHECK);
    faultbook_kit_prove(&g_book, FIRST, CHECK);
    CHECK_EQ_U64(test, faultbook_kit_choose(&g_book, FIRST, FAULTBOOK_NEW_CHECK, CHECK), FAULTBOOK_YES);
    CHECK_EQ_U64(test, faultbook_may_close(&g_book, FIRST, TODAY), FAULTBOOK_YES);
    CHECK_EQ_U64(test, faultbook_kit_choose(&g_book, FIRST, FAULTBOOK_NEW_CHECK, OTHER), FAULTBOOK_YES);
    CHECK_EQ_U64(test, faultbook_may_close(&g_book, FIRST, TODAY), FAULTBOOK_NOT_PROVEN);
    faultbook_kit_prove(&g_book, FIRST, OTHER);
    CHECK_EQ_U64(test, faultbook_kit_choose(&g_book, FIRST, FAULTBOOK_SMALLER_TEST, OTHER), FAULTBOOK_YES);
    CHECK_EQ_U64(test, faultbook_may_close(&g_book, FIRST, TODAY), FAULTBOOK_NOT_PROVEN);
}

static void t_the_same_answer_without_a_check_keeps_the_proof(ctest_t *test) {
    begin();
    CHECK_EQ_U64(test, faultbook_kit_choose(&g_book, FIRST, FAULTBOOK_SMALLER_TEST, 0), FAULTBOOK_YES);
    faultbook_kit_prove(&g_book, FIRST, CHECK);
    CHECK_EQ_U64(test, faultbook_kit_choose(&g_book, FIRST, FAULTBOOK_SMALLER_TEST, 0), FAULTBOOK_YES);
    CHECK_EQ_U64(test, faultbook_find(&g_book, FIRST)->check, CHECK);
    CHECK_EQ_U64(test, faultbook_may_close(&g_book, FIRST, TODAY), FAULTBOOK_YES);
    CHECK_EQ_U64(test, faultbook_kit_choose(&g_book, FIRST, FAULTBOOK_NEW_CHECK, 0), FAULTBOOK_YES);
    CHECK_EQ_U64(test, faultbook_find(&g_book, FIRST)->check, 0);
    CHECK_EQ_U64(test, faultbook_may_close(&g_book, FIRST, TODAY), FAULTBOOK_NOT_PROVEN);
}

static void t_only_the_three_answers_that_are_tests_need_a_check(ctest_t *test) {
    for (uint32_t answer = FAULTBOOK_BY_DESIGN; answer <= FAULTBOOK_REHEARSAL; answer++) {
        bool is_test = answer >= FAULTBOOK_LINE_IN_A_TEST && answer <= FAULTBOOK_NEW_CHECK;
        begin();
        CHECK_EQ_U64(test, faultbook_kit_choose(&g_book, FIRST, (faultbook_answer)answer, 0), FAULTBOOK_YES);
        CHECK_EQ_U64(test, faultbook_kit_prove(&g_book, FIRST, 0), is_test ? FAULTBOOK_INCOMPLETE : FAULTBOOK_YES);
        CHECK_EQ_U64(test, faultbook_kit_prove(&g_book, FIRST, CHECK), FAULTBOOK_YES);
        CHECK_EQ_U64(test, faultbook_find(&g_book, FIRST)->check, CHECK);
        CHECK_EQ_U64(test, faultbook_kit_close(&g_book, FIRST, TODAY), FAULTBOOK_YES);
    }
}

static void t_first_the_kind_then_the_answer_then_the_proof(ctest_t *test) {
    begin();
    faultbook_kit_open(&g_book, SECOND, 0);
    CHECK_EQ_U64(test, faultbook_kit_choose(&g_book, SECOND, FAULTBOOK_LIMIT, 0), FAULTBOOK_NO_KIND);
    CHECK_EQ_U64(test, faultbook_kit_prove(&g_book, SECOND, CHECK), FAULTBOOK_NOTHING_CHOSEN);
    faultbook_kit_kind(&g_book, SECOND, KIND);
    CHECK_EQ_U64(test, faultbook_kit_prove(&g_book, SECOND, CHECK), FAULTBOOK_NOTHING_CHOSEN);
    CHECK_EQ_U64(test, faultbook_kit_choose(&g_book, SECOND, FAULTBOOK_NO_ANSWER, 0), FAULTBOOK_INCOMPLETE);
    CHECK_EQ_U64(test, faultbook_kit_choose(&g_book, SECOND, (faultbook_answer)(FAULTBOOK_REHEARSAL + 1), 0), FAULTBOOK_INCOMPLETE);
    CHECK_EQ_U64(test, faultbook_kit_choose(&g_book, SECOND, FAULTBOOK_LIMIT, 0), FAULTBOOK_YES);
}

static void t_a_fault_with_a_guard_takes_nothing_more(ctest_t *test) {
    begin();
    faultbook_kit_prove(&g_book, FIRST, CHECK);
    faultbook_kit_close(&g_book, FIRST, TODAY);
    CHECK_EQ_U64(test, faultbook_kit_choose(&g_book, FIRST, FAULTBOOK_LIMIT, 0), FAULTBOOK_ALREADY_CLOSED);
    CHECK_EQ_U64(test, faultbook_kit_prove(&g_book, FIRST, CHECK), FAULTBOOK_ALREADY_CLOSED);
    CHECK_EQ_U64(test, faultbook_kit_excuse(&g_book, FIRST, YES, END), FAULTBOOK_ALREADY_CLOSED);
    CHECK_EQ_U64(test, faultbook_kit_close(&g_book, FIRST, TODAY), FAULTBOOK_ALREADY_CLOSED);
}

static void t_a_fault_nobody_opened_is_refused(ctest_t *test) {
    begin();
    CHECK(test, faultbook_find(&g_book, UNKNOWN) == NULL);
    CHECK_EQ_U64(test, faultbook_kit_kind(&g_book, UNKNOWN, KIND), FAULTBOOK_NO_SUCH_FAULT);
    CHECK_EQ_U64(test, faultbook_kit_choose(&g_book, UNKNOWN, FAULTBOOK_LIMIT, 0), FAULTBOOK_NO_SUCH_FAULT);
    CHECK_EQ_U64(test, faultbook_kit_prove(&g_book, UNKNOWN, CHECK), FAULTBOOK_NO_SUCH_FAULT);
    CHECK_EQ_U64(test, faultbook_kit_excuse(&g_book, UNKNOWN, YES, END), FAULTBOOK_NO_SUCH_FAULT);
    CHECK_EQ_U64(test, faultbook_kit_close(&g_book, UNKNOWN, TODAY), FAULTBOOK_NO_SUCH_FAULT);
    CHECK_EQ_U64(test, faultbook_kit_again(&g_book, UNKNOWN, TODAY), FAULTBOOK_NO_SUCH_FAULT);
}

CTEST_SUITE("faultbook_r9",
            {"a_repair_alone_does_not_close_a_fault", t_a_repair_alone_does_not_close_a_fault},
            {"a_proven_control_closes_a_fault", t_a_proven_control_closes_a_fault},
            {"an_exception_without_a_yes_or_without_an_end_is_refused", t_an_exception_without_a_yes_or_without_an_end_is_refused},
            {"the_day_an_exception_ends_the_fault_is_open_again", t_the_day_an_exception_ends_the_fault_is_open_again},
            {"an_exception_that_ended_before_the_asking_closes_nothing", t_an_exception_that_ended_before_the_asking_closes_nothing},
            {"a_newer_exception_moves_the_end", t_a_newer_exception_moves_the_end},
            {"a_control_proven_during_an_exception_keeps_the_fault_closed", t_a_control_proven_during_an_exception_keeps_the_fault_closed},
            {"a_proven_control_counts_after_the_exception_has_ended", t_a_proven_control_counts_after_the_exception_has_ended},
            {"a_proof_belongs_to_the_answer_that_was_chosen", t_a_proof_belongs_to_the_answer_that_was_chosen},
            {"the_same_answer_without_a_check_keeps_the_proof", t_the_same_answer_without_a_check_keeps_the_proof},
            {"only_the_three_answers_that_are_tests_need_a_check", t_only_the_three_answers_that_are_tests_need_a_check},
            {"first_the_kind_then_the_answer_then_the_proof", t_first_the_kind_then_the_answer_then_the_proof},
            {"a_fault_with_a_guard_takes_nothing_more", t_a_fault_with_a_guard_takes_nothing_more},
            {"a_fault_nobody_opened_is_refused", t_a_fault_nobody_opened_is_refused})
