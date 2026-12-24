#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/faultbook/faultbook.h"
#include "lib/ds/faultbook/tests/faultbook_kit.h"

enum { FIRST = 1, SECOND = 2, THIRD = 3, FOURTH = 4, BACK = 5, GONE = 99, TODAY = FAULTBOOK_KIT_TODAY, END = FAULTBOOK_KIT_END };
enum { KIND = FAULTBOOK_KIT_KIND, OTHER_KIND = FAULTBOOK_KIT_OTHER_KIND, YES = FAULTBOOK_KIT_ANSWER_YES };
enum { CHECK = FAULTBOOK_KIT_CHECK, OTHER = FAULTBOOK_KIT_OTHER_CHECK };

static faultbook g_book;

static void begin(void) {
    memset(&g_book, 0, sizeof g_book);
    faultbook_kit_guard(&g_book, FIRST, KIND, CHECK);
}

static void control_is(ctest_t *test, uint64_t fault, faultbook_control wanted) {
    CHECK_EQ_U64(test, faultbook_find(&g_book, fault)->control, wanted);
}

static void t_a_fault_that_comes_back_marks_its_control(ctest_t *test) {
    begin();
    control_is(test, FIRST, FAULTBOOK_CONTROL_PROVEN);
    CHECK_EQ_U64(test, faultbook_kit_open(&g_book, BACK, FIRST), FAULTBOOK_YES);
    control_is(test, FIRST, FAULTBOOK_CONTROL_NOT_ENOUGH);
    CHECK_EQ_U64(test, faultbook_find(&g_book, FIRST)->how, FAULTBOOK_BY_CONTROL);
    CHECK_EQ_U64(test, faultbook_find(&g_book, BACK)->earlier, FIRST);
    CHECK_EQ_U64(test, faultbook_find(&g_book, BACK)->how, FAULTBOOK_STANDS_OPEN);
    CHECK_EQ_U64(test, faultbook_kit_close(&g_book, BACK, TODAY), FAULTBOOK_NOT_PROVEN);
    CHECK_EQ_U64(test, faultbook_kit_kind(&g_book, BACK, KIND), FAULTBOOK_ASKS_FOR_A_SWEEP);
}

static void t_the_mark_reaches_the_same_check_in_the_same_kind(ctest_t *test) {
    begin();
    faultbook_kit_guard(&g_book, SECOND, KIND, CHECK);
    faultbook_kit_guard(&g_book, THIRD, OTHER_KIND, CHECK);
    faultbook_kit_guard(&g_book, FOURTH, KIND, OTHER);
    faultbook_kit_open(&g_book, BACK, FIRST);
    control_is(test, SECOND, FAULTBOOK_CONTROL_NOT_ENOUGH);
    control_is(test, THIRD, FAULTBOOK_CONTROL_PROVEN);
    control_is(test, FOURTH, FAULTBOOK_CONTROL_PROVEN);
}

static void t_a_marked_control_closes_nothing_until_it_is_proven_anew(ctest_t *test) {
    begin();
    faultbook_kit_repair(&g_book, SECOND, KIND, CHECK);
    faultbook_kit_repair(&g_book, THIRD, KIND, CHECK);
    faultbook_kit_prove(&g_book, SECOND, CHECK);
    faultbook_kit_open(&g_book, BACK, FIRST);
    control_is(test, THIRD, FAULTBOOK_CONTROL_NOT_PROVEN);
    CHECK_EQ_U64(test, faultbook_kit_close(&g_book, SECOND, TODAY), FAULTBOOK_NOT_ENOUGH);
    CHECK_EQ_U64(test, faultbook_kit_prove(&g_book, SECOND, CHECK), FAULTBOOK_YES);
    CHECK_EQ_U64(test, faultbook_kit_close(&g_book, SECOND, TODAY), FAULTBOOK_YES);
}

static void t_the_same_answer_again_keeps_the_mark(ctest_t *test) {
    begin();
    faultbook_kit_repair(&g_book, SECOND, KIND, 0);
    faultbook_kit_prove(&g_book, SECOND, CHECK);
    faultbook_kit_open(&g_book, BACK, FIRST);
    CHECK_EQ_U64(test, faultbook_kit_choose(&g_book, SECOND, FAULTBOOK_NEW_CHECK, 0), FAULTBOOK_YES);
    control_is(test, SECOND, FAULTBOOK_CONTROL_NOT_ENOUGH);
    CHECK_EQ_U64(test, faultbook_kit_choose(&g_book, SECOND, FAULTBOOK_NEW_CHECK, CHECK), FAULTBOOK_YES);
    control_is(test, SECOND, FAULTBOOK_CONTROL_NOT_ENOUGH);
    CHECK_EQ_U64(test, faultbook_find(&g_book, SECOND)->check, CHECK);
}

static uint32_t guard_by_design(uint64_t fault) {
    faultbook_kit_open(&g_book, fault, 0);
    faultbook_kit_kind(&g_book, fault, KIND);
    faultbook_kit_choose(&g_book, fault, FAULTBOOK_BY_DESIGN, 0);
    faultbook_kit_prove(&g_book, fault, 0);
    return faultbook_kit_close(&g_book, fault, TODAY);
}

static void t_a_control_without_a_check_is_marked_alone(ctest_t *test) {
    memset(&g_book, 0, sizeof g_book);
    CHECK_EQ_U64(test, guard_by_design(FIRST), FAULTBOOK_YES);
    CHECK_EQ_U64(test, guard_by_design(SECOND), FAULTBOOK_YES);
    faultbook_kit_open(&g_book, BACK, FIRST);
    control_is(test, FIRST, FAULTBOOK_CONTROL_NOT_ENOUGH);
    control_is(test, SECOND, FAULTBOOK_CONTROL_PROVEN);
}

static void t_a_fault_that_is_still_open_is_not_opened_twice(ctest_t *test) {
    faultbook_fact fact = faultbook_kit_opening(BACK, SECOND);
    begin();
    faultbook_kit_repair(&g_book, SECOND, KIND, CHECK);
    CHECK_EQ_U64(test, faultbook_kit_try(&g_book, &fact), FAULTBOOK_EARLIER_IS_OPEN);
    faultbook_kit_excuse(&g_book, SECOND, YES, END);
    faultbook_kit_close(&g_book, SECOND, TODAY);
    fact.day = END;
    CHECK_EQ_U64(test, faultbook_kit_try(&g_book, &fact), FAULTBOOK_EARLIER_IS_OPEN);
    fact.day = END - 1;
    CHECK_EQ_U64(test, faultbook_kit_try(&g_book, &fact), FAULTBOOK_YES);
    CHECK_EQ_U64(test, faultbook_find(&g_book, SECOND)->how, FAULTBOOK_BY_EXCEPTION);
    control_is(test, FIRST, FAULTBOOK_CONTROL_PROVEN);
}

static void t_an_earlier_fault_that_has_left_the_book_is_no_reason_to_refuse(ctest_t *test) {
    begin();
    CHECK_EQ_U64(test, faultbook_kit_open(&g_book, BACK, GONE), FAULTBOOK_YES);
    CHECK_EQ_U64(test, faultbook_find(&g_book, BACK)->earlier, GONE);
    control_is(test, FIRST, FAULTBOOK_CONTROL_PROVEN);
}

CTEST_SUITE("faultbook_return",
            {"a_fault_that_comes_back_marks_its_control", t_a_fault_that_comes_back_marks_its_control},
            {"the_mark_reaches_the_same_check_in_the_same_kind", t_the_mark_reaches_the_same_check_in_the_same_kind},
            {"a_marked_control_closes_nothing_until_it_is_proven_anew", t_a_marked_control_closes_nothing_until_it_is_proven_anew},
            {"the_same_answer_again_keeps_the_mark", t_the_same_answer_again_keeps_the_mark},
            {"a_control_without_a_check_is_marked_alone", t_a_control_without_a_check_is_marked_alone},
            {"a_fault_that_is_still_open_is_not_opened_twice", t_a_fault_that_is_still_open_is_not_opened_twice},
            {"an_earlier_fault_that_has_left_the_book_is_no_reason_to_refuse",
             t_an_earlier_fault_that_has_left_the_book_is_no_reason_to_refuse})
