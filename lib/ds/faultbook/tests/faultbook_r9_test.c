#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/faultbook/faultbook.h"
#include "lib/ds/faultbook/tests/faultbook_kit.h"

enum { FIRST = 1, SECOND = 2, UNKNOWN = 9 };
enum { KIND = FAULTBOOK_KIT_KIND, CHECK = FAULTBOOK_KIT_CHECK, OTHER = FAULTBOOK_KIT_OTHER_CHECK, YES = FAULTBOOK_KIT_ANSWER_YES };

static const uint64_t NOW = FAULTBOOK_KIT_NOW;
static const uint64_t END = FAULTBOOK_KIT_END;
static faultbook g_book;

static void begin(void) {
    memset(&g_book, 0, sizeof g_book);
    (void)faultbook_kit_repair(&g_book, FIRST, KIND, CHECK);
    (void)faultbook_kit_item_fact(&g_book, FAULTBOOK_ITEM_GOES_TO_LANDING, FIRST);
    (void)faultbook_kit_wait(&g_book, FIRST);
}

static void t_a_repair_alone_does_not_close_a_fault(ctest_t *test) {
    begin();
    CHECK_EQ_U64(test, faultbook_find(&g_book, FIRST)->answer, FAULTBOOK_NEW_CHECK);
    CHECK_EQ_U64(test, faultbook_may_close(&g_book, FIRST, NOW), FAULTBOOK_NOT_PROVEN);
    CHECK_EQ_U64(test, faultbook_kit_close(&g_book, FIRST, NOW), FAULTBOOK_NOT_PROVEN);
    CHECK(test, faultbook_next_to_close(&g_book, NOW) == NULL);
    CHECK_EQ_U64(test, faultbook_find(&g_book, FIRST)->how, FAULTBOOK_STANDS_OPEN);
    CHECK_EQ_U64(test, g_book.held, 1);
}

static void t_a_proven_control_closes_a_fault(ctest_t *test) {
    begin();
    CHECK_EQ_U64(test, faultbook_kit_prove(&g_book, FIRST, CHECK), FAULTBOOK_YES);
    CHECK_EQ_U64(test, faultbook_find(&g_book, FIRST)->how, FAULTBOOK_STANDS_OPEN);
    CHECK_EQ_U64(test, faultbook_may_close(&g_book, FIRST, NOW), FAULTBOOK_YES);
    CHECK(test, faultbook_next_to_close(&g_book, NOW) == faultbook_find(&g_book, FIRST));
    CHECK_EQ_U64(test, faultbook_kit_close(&g_book, FIRST, NOW), FAULTBOOK_YES);
    CHECK_EQ_U64(test, faultbook_find(&g_book, FIRST)->how, FAULTBOOK_BY_CONTROL);
    CHECK_EQ_U64(test, faultbook_find(&g_book, FIRST)->closed_us, NOW);
    CHECK_EQ_U64(test, g_book.held, 0);
    CHECK_EQ_U64(test, faultbook_may_close(&g_book, FIRST, NOW), FAULTBOOK_ALREADY_CLOSED);
    CHECK(test, faultbook_next_to_close(&g_book, NOW) == NULL);
}

static void t_an_exception_without_a_yes_or_without_an_end_is_refused(ctest_t *test) {
    begin();
    CHECK_EQ_U64(test, faultbook_kit_excuse(&g_book, FIRST, 0, END), FAULTBOOK_NO_YES);
    CHECK_EQ_U64(test, faultbook_kit_excuse(&g_book, FIRST, YES, 0), FAULTBOOK_NO_END);
    CHECK_EQ_U64(test, faultbook_kit_excuse(&g_book, FIRST, YES, NOW - 1), FAULTBOOK_ENDED);
    CHECK_EQ_U64(test, faultbook_kit_excuse(&g_book, FIRST, YES, NOW), FAULTBOOK_ENDED);
    CHECK_EQ_U64(test, faultbook_may_close(&g_book, FIRST, NOW), FAULTBOOK_NOT_PROVEN);
    CHECK_EQ_U64(test, faultbook_kit_excuse(&g_book, FIRST, YES, NOW + 1), FAULTBOOK_YES);
    CHECK_EQ_U64(test, faultbook_may_close(&g_book, FIRST, NOW), FAULTBOOK_YES);
}

static void t_at_exactly_the_moment_the_exception_is_over(ctest_t *test) {
    begin();
    (void)faultbook_kit_excuse(&g_book, FIRST, YES, END);
    CHECK_EQ_U64(test, faultbook_kit_close(&g_book, FIRST, NOW), FAULTBOOK_YES);
    CHECK_EQ_U64(test, faultbook_find(&g_book, FIRST)->how, FAULTBOOK_BY_EXCEPTION);
    CHECK(test, !faultbook_is_open(faultbook_find(&g_book, FIRST), END - 1));
    CHECK(test, faultbook_next_to_open(&g_book, END - 1) == NULL);
    CHECK_EQ_U64(test, faultbook_may_close(&g_book, FIRST, END - 1), FAULTBOOK_ALREADY_CLOSED);
    CHECK_EQ_U64(test, faultbook_kit_again(&g_book, FIRST, END - 1), FAULTBOOK_ALREADY_CLOSED);
    CHECK(test, faultbook_is_open(faultbook_find(&g_book, FIRST), END));
    CHECK(test, faultbook_next_to_open(&g_book, END) == faultbook_find(&g_book, FIRST));
    CHECK_EQ_U64(test, faultbook_may_close(&g_book, FIRST, END), FAULTBOOK_ENDED);
    CHECK_EQ_U64(test, faultbook_kit_again(&g_book, FIRST, END), FAULTBOOK_YES);
    CHECK_EQ_U64(test, faultbook_find(&g_book, FIRST)->how, FAULTBOOK_STANDS_OPEN);
    CHECK_EQ_U64(test, faultbook_find(&g_book, FIRST)->closed_us, 0);
    CHECK(test, faultbook_next_to_open(&g_book, END) == NULL);
    CHECK_EQ_U64(test, faultbook_kit_close(&g_book, FIRST, END), FAULTBOOK_ENDED);
    CHECK_EQ_U64(test, faultbook_kit_again(&g_book, FIRST, END), FAULTBOOK_STILL_OPEN);
    CHECK_EQ_U64(test, g_book.held, 1);
}

static void t_an_exception_that_ended_before_the_asking_closes_nothing(ctest_t *test) {
    begin();
    (void)faultbook_kit_excuse(&g_book, FIRST, YES, END);
    CHECK_EQ_U64(test, faultbook_kit_close(&g_book, FIRST, END), FAULTBOOK_ENDED);
    CHECK_EQ_U64(test, faultbook_kit_close(&g_book, FIRST, END - 1), FAULTBOOK_YES);
}

static void t_a_newer_exception_moves_the_end(ctest_t *test) {
    begin();
    (void)faultbook_kit_excuse(&g_book, FIRST, YES, END);
    (void)faultbook_kit_close(&g_book, FIRST, NOW);
    CHECK_EQ_U64(test, faultbook_kit_excuse(&g_book, FIRST, YES + 1, END + 1), FAULTBOOK_YES);
    CHECK_EQ_U64(test, faultbook_find(&g_book, FIRST)->yes, YES + 1);
    CHECK(test, faultbook_next_to_open(&g_book, END) == NULL);
    CHECK(test, faultbook_next_to_open(&g_book, END + 1) != NULL);
}

static void t_a_control_proven_during_an_exception_closes_for_good(ctest_t *test) {
    begin();
    (void)faultbook_kit_excuse(&g_book, FIRST, YES, END);
    (void)faultbook_kit_close(&g_book, FIRST, NOW);
    CHECK_EQ_U64(test, g_book.held, 1);
    CHECK_EQ_U64(test, faultbook_kit_prove(&g_book, FIRST, CHECK), FAULTBOOK_YES);
    CHECK_EQ_U64(test, faultbook_find(&g_book, FIRST)->how, FAULTBOOK_BY_EXCEPTION);
    CHECK(test, faultbook_next_to_close(&g_book, NOW) == faultbook_find(&g_book, FIRST));
    CHECK_EQ_U64(test, faultbook_kit_close(&g_book, FIRST, NOW), FAULTBOOK_YES);
    CHECK_EQ_U64(test, faultbook_find(&g_book, FIRST)->how, FAULTBOOK_BY_CONTROL);
    CHECK_EQ_U64(test, g_book.held, 0);
    CHECK(test, faultbook_next_to_open(&g_book, END) == NULL);
    CHECK_EQ_U64(test, faultbook_kit_again(&g_book, FIRST, END), FAULTBOOK_ALREADY_CLOSED);
}

static void t_a_proven_control_counts_after_the_exception_has_ended(ctest_t *test) {
    begin();
    (void)faultbook_kit_excuse(&g_book, FIRST, YES, END);
    (void)faultbook_kit_prove(&g_book, FIRST, CHECK);
    CHECK_EQ_U64(test, faultbook_kit_close(&g_book, FIRST, END), FAULTBOOK_YES);
    CHECK_EQ_U64(test, faultbook_find(&g_book, FIRST)->how, FAULTBOOK_BY_CONTROL);
}

static void t_a_proof_belongs_to_the_answer_that_was_chosen(ctest_t *test) {
    begin();
    CHECK_EQ_U64(test, faultbook_kit_prove(&g_book, FIRST, OTHER), FAULTBOOK_OTHER_CHECK);
    CHECK_EQ_U64(test, faultbook_kit_prove(&g_book, FIRST, 0), FAULTBOOK_OTHER_CHECK);
    (void)faultbook_kit_prove(&g_book, FIRST, CHECK);
    CHECK_EQ_U64(test, faultbook_may_close(&g_book, FIRST, NOW), FAULTBOOK_YES);
    CHECK_EQ_U64(test, faultbook_kit_choose(&g_book, FIRST, FAULTBOOK_NEW_CHECK, OTHER), FAULTBOOK_YES);
    CHECK_EQ_U64(test, faultbook_may_close(&g_book, FIRST, NOW), FAULTBOOK_NOT_PROVEN);
    CHECK_EQ_U64(test, faultbook_kit_prove(&g_book, FIRST, OTHER), FAULTBOOK_YES);
}

static void t_a_late_proof_of_an_older_answer_counts_nothing(ctest_t *test) {
    faultbook_fact answer = faultbook_kit_answer(FIRST, CHECK, FIRST);
    begin();
    (void)faultbook_kit_prove(&g_book, FIRST, CHECK);
    answer.answered++;
    CHECK_EQ_U64(test, faultbook_kit_try(&g_book, &answer), FAULTBOOK_YES);
    CHECK_EQ_U64(test, faultbook_may_close(&g_book, FIRST, NOW), FAULTBOOK_NOT_PROVEN);
    CHECK_EQ_U64(test, faultbook_kit_prove(&g_book, FIRST, CHECK), FAULTBOOK_OTHER_ANSWER);
    answer.what = FAULTBOOK_PROVEN;
    CHECK_EQ_U64(test, faultbook_kit_try(&g_book, &answer), FAULTBOOK_YES);
    CHECK_EQ_U64(test, faultbook_may_close(&g_book, FIRST, NOW), FAULTBOOK_YES);
}

static void t_only_the_three_answers_that_are_tests_need_a_check(ctest_t *test) {
    for (uint32_t answer = FAULTBOOK_BY_DESIGN; answer <= FAULTBOOK_REHEARSAL; answer++) {
        bool is_test = answer >= FAULTBOOK_LINE_IN_A_TEST && answer <= FAULTBOOK_NEW_CHECK;
        begin();
        CHECK_EQ_U64(test, faultbook_kit_choose(&g_book, FIRST, (faultbook_answer)answer, 0), FAULTBOOK_YES);
        CHECK_EQ_U64(test, faultbook_kit_prove(&g_book, FIRST, 0), is_test ? FAULTBOOK_INCOMPLETE : FAULTBOOK_YES);
        CHECK_EQ_U64(test, faultbook_kit_prove(&g_book, FIRST, CHECK), FAULTBOOK_YES);
        CHECK_EQ_U64(test, faultbook_find(&g_book, FIRST)->check, CHECK);
        CHECK_EQ_U64(test, faultbook_kit_close(&g_book, FIRST, NOW), FAULTBOOK_YES);
    }
}

static void t_first_the_kind_then_the_answer_then_the_proof(ctest_t *test) {
    faultbook_fact answer = faultbook_kit_answer(SECOND, CHECK, 0);
    begin();
    (void)faultbook_kit_open(&g_book, SECOND, 0);
    CHECK_EQ_U64(test, faultbook_kit_choose(&g_book, SECOND, FAULTBOOK_LIMIT, 0), FAULTBOOK_NO_KIND);
    CHECK_EQ_U64(test, faultbook_kit_prove(&g_book, SECOND, CHECK), FAULTBOOK_NOTHING_CHOSEN);
    (void)faultbook_kit_kind(&g_book, SECOND, KIND);
    CHECK_EQ_U64(test, faultbook_kit_prove(&g_book, SECOND, CHECK), FAULTBOOK_NOTHING_CHOSEN);
    CHECK_EQ_U64(test, faultbook_kit_choose(&g_book, SECOND, FAULTBOOK_NO_ANSWER, 0), FAULTBOOK_INCOMPLETE);
    CHECK_EQ_U64(test, faultbook_kit_choose(&g_book, SECOND, (faultbook_answer)(FAULTBOOK_REHEARSAL + 1), 0), FAULTBOOK_INCOMPLETE);
    CHECK_EQ_U64(test, faultbook_kit_try(&g_book, &answer), FAULTBOOK_INCOMPLETE);
    answer.item = faultbook_kit_item(SECOND);
    answer.answered = 0;
    CHECK_EQ_U64(test, faultbook_kit_try(&g_book, &answer), FAULTBOOK_INCOMPLETE);
    CHECK_EQ_U64(test, faultbook_kit_choose(&g_book, SECOND, FAULTBOOK_LIMIT, 0), FAULTBOOK_YES);
}

static void t_a_fault_with_a_guard_takes_nothing_more(ctest_t *test) {
    begin();
    (void)faultbook_kit_open(&g_book, SECOND, 0);
    (void)faultbook_kit_prove(&g_book, FIRST, CHECK);
    (void)faultbook_kit_close(&g_book, FIRST, NOW);
    CHECK_EQ_U64(test, faultbook_kit_kind(&g_book, FIRST, KIND + 1), FAULTBOOK_ALREADY_CLOSED);
    CHECK_EQ_U64(test, faultbook_kit_choose(&g_book, FIRST, FAULTBOOK_LIMIT, 0), FAULTBOOK_ALREADY_CLOSED);
    CHECK_EQ_U64(test, faultbook_kit_prove(&g_book, FIRST, CHECK), FAULTBOOK_ALREADY_CLOSED);
    CHECK_EQ_U64(test, faultbook_kit_excuse(&g_book, FIRST, YES, END), FAULTBOOK_ALREADY_CLOSED);
    CHECK_EQ_U64(test, faultbook_kit_close(&g_book, FIRST, NOW), FAULTBOOK_ALREADY_CLOSED);
    CHECK_EQ_U64(test, faultbook_kit_none(&g_book, FIRST, YES), FAULTBOOK_ALREADY_CLOSED);
    CHECK_EQ_U64(test, faultbook_kit_double(&g_book, FIRST, SECOND), FAULTBOOK_ALREADY_CLOSED);
}

static void t_a_fault_nobody_opened_is_refused(ctest_t *test) {
    begin();
    CHECK(test, faultbook_find(&g_book, UNKNOWN) == NULL);
    CHECK(test, faultbook_find_item(&g_book, faultbook_kit_item(UNKNOWN)) == NULL);
    CHECK_EQ_U64(test, faultbook_kit_kind(&g_book, UNKNOWN, KIND), FAULTBOOK_NO_SUCH_FAULT);
    CHECK_EQ_U64(test, faultbook_kit_choose(&g_book, UNKNOWN, FAULTBOOK_LIMIT, 0), FAULTBOOK_NO_SUCH_FAULT);
    CHECK_EQ_U64(test, faultbook_kit_prove(&g_book, UNKNOWN, CHECK), FAULTBOOK_NO_SUCH_FAULT);
    CHECK_EQ_U64(test, faultbook_kit_excuse(&g_book, UNKNOWN, YES, END), FAULTBOOK_NO_SUCH_FAULT);
    CHECK_EQ_U64(test, faultbook_kit_close(&g_book, UNKNOWN, NOW), FAULTBOOK_NO_SUCH_FAULT);
    CHECK_EQ_U64(test, faultbook_kit_again(&g_book, UNKNOWN, NOW), FAULTBOOK_NO_SUCH_FAULT);
    CHECK_EQ_U64(test, faultbook_kit_none(&g_book, UNKNOWN, YES), FAULTBOOK_NO_SUCH_FAULT);
    CHECK_EQ_U64(test, faultbook_kit_double(&g_book, UNKNOWN, FIRST), FAULTBOOK_NO_SUCH_FAULT);
}

CTEST_SUITE("faultbook_r9",
            {"a_repair_alone_does_not_close_a_fault", t_a_repair_alone_does_not_close_a_fault},
            {"a_proven_control_closes_a_fault", t_a_proven_control_closes_a_fault},
            {"an_exception_without_a_yes_or_without_an_end_is_refused", t_an_exception_without_a_yes_or_without_an_end_is_refused},
            {"at_exactly_the_moment_the_exception_is_over", t_at_exactly_the_moment_the_exception_is_over},
            {"an_exception_that_ended_before_the_asking_closes_nothing", t_an_exception_that_ended_before_the_asking_closes_nothing},
            {"a_newer_exception_moves_the_end", t_a_newer_exception_moves_the_end},
            {"a_control_proven_during_an_exception_closes_for_good", t_a_control_proven_during_an_exception_closes_for_good},
            {"a_proven_control_counts_after_the_exception_has_ended", t_a_proven_control_counts_after_the_exception_has_ended},
            {"a_proof_belongs_to_the_answer_that_was_chosen", t_a_proof_belongs_to_the_answer_that_was_chosen},
            {"a_late_proof_of_an_older_answer_counts_nothing", t_a_late_proof_of_an_older_answer_counts_nothing},
            {"only_the_three_answers_that_are_tests_need_a_check", t_only_the_three_answers_that_are_tests_need_a_check},
            {"first_the_kind_then_the_answer_then_the_proof", t_first_the_kind_then_the_answer_then_the_proof},
            {"a_fault_with_a_guard_takes_nothing_more", t_a_fault_with_a_guard_takes_nothing_more},
            {"a_fault_nobody_opened_is_refused", t_a_fault_nobody_opened_is_refused})
