#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/faultbook/faultbook.h"
#include "lib/ds/faultbook/tests/faultbook_kit.h"

enum { FIRST = 1, SECOND = 2, THIRD = 3, FOURTH = 4, BACK = 5, GONE = 99 };
enum { KIND = FAULTBOOK_KIT_KIND, OTHER_KIND = FAULTBOOK_KIT_OTHER_KIND, YES = FAULTBOOK_KIT_ANSWER_YES };
enum { CHECK = FAULTBOOK_KIT_CHECK, OTHER = FAULTBOOK_KIT_OTHER_CHECK };

static const uint64_t NOW = FAULTBOOK_KIT_NOW;
static const uint64_t END = FAULTBOOK_KIT_END;
static faultbook g_book;

static void begin(void) {
    memset(&g_book, 0, sizeof g_book);
    (void)faultbook_kit_guard(&g_book, FIRST, KIND, CHECK);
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
    CHECK_EQ_U64(test, faultbook_find(&g_book, FIRST)->check, CHECK);
    CHECK_EQ_U64(test, faultbook_find(&g_book, BACK)->earlier, FIRST);
    CHECK_EQ_U64(test, faultbook_find(&g_book, BACK)->how, FAULTBOOK_STANDS_OPEN);
    CHECK_EQ_U64(test, faultbook_kit_close(&g_book, BACK, NOW), FAULTBOOK_NOT_PROVEN);
    CHECK_EQ_U64(test, faultbook_kit_kind(&g_book, BACK, KIND), FAULTBOOK_ASKS_FOR_A_SWEEP);
}

static void t_the_mark_reaches_the_same_check_in_the_same_kind(ctest_t *test) {
    begin();
    (void)faultbook_kit_guard(&g_book, SECOND, KIND, CHECK);
    (void)faultbook_kit_guard(&g_book, THIRD, OTHER_KIND, CHECK);
    (void)faultbook_kit_guard(&g_book, FOURTH, KIND, OTHER);
    (void)faultbook_kit_open(&g_book, BACK, FIRST);
    control_is(test, SECOND, FAULTBOOK_CONTROL_NOT_ENOUGH);
    control_is(test, THIRD, FAULTBOOK_CONTROL_PROVEN);
    control_is(test, FOURTH, FAULTBOOK_CONTROL_PROVEN);
}

static void t_a_check_that_failed_proves_no_other_fault(ctest_t *test) {
    begin();
    (void)faultbook_kit_repair(&g_book, SECOND, KIND, CHECK);
    (void)faultbook_kit_repair(&g_book, THIRD, KIND, CHECK);
    (void)faultbook_kit_prove(&g_book, SECOND, CHECK);
    (void)faultbook_kit_land(&g_book, SECOND);
    CHECK_EQ_U64(test, faultbook_may_close(&g_book, SECOND, NOW), FAULTBOOK_YES);
    (void)faultbook_kit_open(&g_book, BACK, FIRST);
    CHECK_EQ_U64(test, faultbook_kit_close(&g_book, SECOND, NOW), FAULTBOOK_NOT_ENOUGH);
    CHECK_EQ_U64(test, faultbook_kit_prove(&g_book, SECOND, CHECK), FAULTBOOK_NOTHING_CHOSEN);
    CHECK_EQ_U64(test, faultbook_kit_prove(&g_book, THIRD, CHECK), FAULTBOOK_NOTHING_CHOSEN);
    (void)faultbook_kit_choose(&g_book, SECOND, FAULTBOOK_NEW_CHECK, CHECK);
    control_is(test, SECOND, FAULTBOOK_CONTROL_NOT_PROVEN);
    (void)faultbook_kit_prove(&g_book, SECOND, CHECK);
    CHECK_EQ_U64(test, faultbook_kit_close(&g_book, SECOND, NOW), FAULTBOOK_YES);
}

static uint32_t guard_by_design(uint64_t fault) {
    (void)faultbook_kit_open(&g_book, fault, 0);
    (void)faultbook_kit_kind(&g_book, fault, KIND);
    (void)faultbook_kit_choose(&g_book, fault, FAULTBOOK_BY_DESIGN, 0);
    (void)faultbook_kit_prove(&g_book, fault, 0);
    (void)faultbook_kit_land(&g_book, fault);
    return faultbook_kit_close(&g_book, fault, NOW);
}

static void t_a_control_without_a_check_is_marked_alone(ctest_t *test) {
    memset(&g_book, 0, sizeof g_book);
    CHECK_EQ_U64(test, guard_by_design(FIRST), FAULTBOOK_YES);
    CHECK_EQ_U64(test, guard_by_design(SECOND), FAULTBOOK_YES);
    (void)faultbook_kit_open(&g_book, BACK, FIRST);
    control_is(test, FIRST, FAULTBOOK_CONTROL_NOT_ENOUGH);
    control_is(test, SECOND, FAULTBOOK_CONTROL_PROVEN);
}

static void t_an_earlier_fault_that_is_still_open_marks_nothing(ctest_t *test) {
    begin();
    (void)faultbook_kit_repair(&g_book, SECOND, KIND, CHECK);
    CHECK_EQ_U64(test, faultbook_kit_open(&g_book, THIRD, SECOND), FAULTBOOK_YES);
    CHECK_EQ_U64(test, faultbook_find(&g_book, THIRD)->earlier, SECOND);
    control_is(test, FIRST, FAULTBOOK_CONTROL_PROVEN);
    (void)faultbook_kit_excuse(&g_book, SECOND, YES, END);
    (void)faultbook_kit_land(&g_book, SECOND);
    CHECK_EQ_U64(test, faultbook_kit_close(&g_book, SECOND, NOW), FAULTBOOK_YES);
    CHECK_EQ_U64(test, faultbook_kit_open(&g_book, FOURTH, SECOND), FAULTBOOK_YES);
    control_is(test, SECOND, FAULTBOOK_CONTROL_NOT_PROVEN);
    control_is(test, FIRST, FAULTBOOK_CONTROL_PROVEN);
}

static void t_a_double_leads_to_the_fault_that_went_on(ctest_t *test) {
    begin();
    (void)faultbook_kit_repair(&g_book, SECOND, KIND, OTHER);
    (void)faultbook_kit_open(&g_book, THIRD, 0);
    (void)faultbook_kit_double(&g_book, THIRD, SECOND);
    (void)faultbook_kit_double(&g_book, SECOND, FIRST);
    CHECK_EQ_U64(test, faultbook_kit_open(&g_book, BACK, THIRD), FAULTBOOK_YES);
    CHECK_EQ_U64(test, faultbook_find(&g_book, BACK)->earlier, FIRST);
    control_is(test, FIRST, FAULTBOOK_CONTROL_NOT_ENOUGH);
}

static void t_an_earlier_fault_that_has_left_the_book_is_no_reason_to_refuse(ctest_t *test) {
    begin();
    CHECK_EQ_U64(test, faultbook_kit_open(&g_book, BACK, GONE), FAULTBOOK_YES);
    CHECK_EQ_U64(test, faultbook_find(&g_book, BACK)->earlier, GONE);
    control_is(test, FIRST, FAULTBOOK_CONTROL_PROVEN);
}

static void t_a_guard_that_was_not_enough_can_still_be_taken_out(ctest_t *test) {
    begin();
    (void)faultbook_kit_open(&g_book, BACK, FIRST);
    CHECK_EQ_U64(test, faultbook_kit_back(&g_book, FIRST), FAULTBOOK_YES);
    CHECK_EQ_U64(test, faultbook_find(&g_book, FIRST)->how, FAULTBOOK_CONTROL_TAKEN_OUT);
    control_is(test, FIRST, FAULTBOOK_CONTROL_NOT_PROVEN);
    CHECK_EQ_U64(test, g_book.held, 2);
}

CTEST_SUITE("faultbook_return",
            {"a_fault_that_comes_back_marks_its_control", t_a_fault_that_comes_back_marks_its_control},
            {"the_mark_reaches_the_same_check_in_the_same_kind", t_the_mark_reaches_the_same_check_in_the_same_kind},
            {"a_check_that_failed_proves_no_other_fault", t_a_check_that_failed_proves_no_other_fault},
            {"a_control_without_a_check_is_marked_alone", t_a_control_without_a_check_is_marked_alone},
            {"an_earlier_fault_that_is_still_open_marks_nothing", t_an_earlier_fault_that_is_still_open_marks_nothing},
            {"a_double_leads_to_the_fault_that_went_on", t_a_double_leads_to_the_fault_that_went_on},
            {"an_earlier_fault_that_has_left_the_book_is_no_reason_to_refuse",
             t_an_earlier_fault_that_has_left_the_book_is_no_reason_to_refuse},
            {"a_guard_that_was_not_enough_can_still_be_taken_out", t_a_guard_that_was_not_enough_can_still_be_taken_out})
