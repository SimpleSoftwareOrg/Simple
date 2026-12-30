#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/faultbook/faultbook.h"
#include "lib/ds/faultbook/tests/faultbook_kit.h"

enum { FIRST = 1, SECOND = 2, WORK = 500, KIND = FAULTBOOK_KIT_KIND, CHECK = FAULTBOOK_KIT_CHECK, YES = FAULTBOOK_KIT_ANSWER_YES };

static const uint64_t NOW = FAULTBOOK_KIT_NOW;
static const uint64_t END = FAULTBOOK_KIT_END;
static faultbook g_book;

static uint32_t verdict(uint64_t fault) {
    return faultbook_may_close(&g_book, fault, NOW);
}

static void answer_and_prove(uint64_t fault, uint64_t made_in) {
    (void)faultbook_kit_choose_in(&g_book, fault, CHECK, made_in);
    (void)faultbook_kit_prove(&g_book, fault, CHECK);
}

static void begin(uint64_t made_in) {
    memset(&g_book, 0, sizeof g_book);
    (void)faultbook_kit_repair(&g_book, FIRST, KIND, CHECK);
    answer_and_prove(FIRST, made_in);
    (void)faultbook_kit_land(&g_book, FIRST);
    (void)faultbook_kit_ended(&g_book, WORK, FAULTBOOK_WORK_ALWAYS_LANDS);
}

static void is_open_again(ctest_t *test, uint64_t taken_out) {
    CHECK_EQ_U64(test, faultbook_kit_close(&g_book, FIRST, NOW), FAULTBOOK_YES);
    CHECK_EQ_U64(test, g_book.held, 0);
    CHECK_EQ_U64(test, faultbook_kit_back(&g_book, taken_out), FAULTBOOK_YES);
    CHECK(test, faultbook_is_open(faultbook_find(&g_book, FIRST), NOW));
    CHECK_EQ_U64(test, g_book.held, 1);
    CHECK_EQ_U64(test, verdict(FIRST), FAULTBOOK_NOT_PROVEN);
    CHECK(test, faultbook_next_to_open(&g_book, NOW) == faultbook_find(&g_book, FIRST));
    CHECK_EQ_U64(test, faultbook_kit_back(&g_book, taken_out), taken_out == FIRST ? FAULTBOOK_YES : FAULTBOOK_UNKNOWN_WORK);
    CHECK_EQ_U64(test, g_book.held, 1);
    CHECK_EQ_U64(test, faultbook_kit_again(&g_book, FIRST, NOW), FAULTBOOK_YES);
    CHECK_EQ_U64(test, faultbook_find(&g_book, FIRST)->how, FAULTBOOK_STANDS_OPEN);
    CHECK_EQ_U64(test, faultbook_find(&g_book, FIRST)->closing, 0);
    CHECK(test, faultbook_next_to_open(&g_book, NOW) == NULL);
}

static void t_a_guard_that_is_taken_out_opens_the_fault_again(ctest_t *test) {
    begin(FIRST);
    is_open_again(test, FIRST);
    begin(WORK);
    is_open_again(test, WORK);
    CHECK_EQ_U64(test, faultbook_find(&g_book, FIRST)->turn, FAULTBOOK_ITEM_WAITING);
    begin(WORK);
    is_open_again(test, FIRST);
}

static void t_a_new_guard_after_the_old_one_was_taken_out_needs_its_landing(ctest_t *test) {
    begin(WORK);
    (void)faultbook_kit_close(&g_book, FIRST, NOW);
    (void)faultbook_kit_back(&g_book, WORK);
    CHECK_EQ_U64(test, faultbook_kit_prove(&g_book, FIRST, CHECK), FAULTBOOK_NOTHING_CHOSEN);
    answer_and_prove(FIRST, WORK);
    CHECK_EQ_U64(test, verdict(FIRST), FAULTBOOK_NOT_LANDED);
    CHECK(test, faultbook_is_open(faultbook_find(&g_book, FIRST), NOW));
    (void)faultbook_kit_again(&g_book, FIRST, NOW);
    CHECK_EQ_U64(test, faultbook_kit_close(&g_book, FIRST, NOW), FAULTBOOK_NOT_LANDED);
    (void)faultbook_kit_ended(&g_book, WORK, FAULTBOOK_WORK_ALWAYS_LANDS);
    CHECK_EQ_U64(test, faultbook_kit_close(&g_book, FIRST, NOW), FAULTBOOK_YES);
}

static void t_a_repair_made_again_has_no_proof(ctest_t *test) {
    begin(FIRST);
    CHECK_EQ_U64(test, faultbook_kit_back(&g_book, FIRST), FAULTBOOK_YES);
    CHECK_EQ_U64(test, faultbook_find(&g_book, FIRST)->turn, FAULTBOOK_ITEM_AT_WORK);
    CHECK_EQ_U64(test, verdict(FIRST), FAULTBOOK_NOT_PROVEN);
    CHECK_EQ_U64(test, faultbook_kit_prove(&g_book, FIRST, CHECK), FAULTBOOK_NOTHING_CHOSEN);
    answer_and_prove(FIRST, FIRST);
    CHECK_EQ_U64(test, verdict(FIRST), FAULTBOOK_NOT_LANDED);
    (void)faultbook_kit_land(&g_book, FIRST);
    CHECK_EQ_U64(test, verdict(FIRST), FAULTBOOK_YES);
}

static void t_a_way_to_an_older_landing_counts_no_more(ctest_t *test) {
    memset(&g_book, 0, sizeof g_book);
    (void)faultbook_kit_repair(&g_book, FIRST, KIND, CHECK);
    (void)faultbook_kit_item_fact(&g_book, FAULTBOOK_ITEM_GOES_TO_LANDING, FIRST);
    (void)faultbook_kit_back(&g_book, FIRST);
    answer_and_prove(FIRST, FIRST);
    (void)faultbook_kit_wait(&g_book, FIRST);
    CHECK_EQ_U64(test, verdict(FIRST), FAULTBOOK_NOT_PROVEN);
}

static void t_a_closed_item_still_waits_after_its_landing_was_taken_back(ctest_t *test) {
    begin(FIRST);
    (void)faultbook_kit_ended(&g_book, FIRST, FAULTBOOK_WORK_MAY_LAND);
    CHECK_EQ_U64(test, verdict(FIRST), FAULTBOOK_YES);
    (void)faultbook_kit_back(&g_book, FIRST);
    CHECK_EQ_U64(test, faultbook_find(&g_book, FIRST)->turn, FAULTBOOK_ITEM_ENDED);
    answer_and_prove(FIRST, FIRST);
    CHECK_EQ_U64(test, verdict(FIRST), FAULTBOOK_NOT_LANDED);
    answer_and_prove(FIRST, WORK);
    (void)faultbook_kit_ended(&g_book, WORK, FAULTBOOK_WORK_ALWAYS_LANDS);
    CHECK_EQ_U64(test, faultbook_kit_close(&g_book, FIRST, NOW), FAULTBOOK_YES);
}

static void has_no_proof(ctest_t *test, faultbook_how how) {
    const faultbook_fault *row = faultbook_find(&g_book, FIRST);
    CHECK_EQ_U64(test, row->how, how);
    CHECK_EQ_U64(test, row->control, FAULTBOOK_CONTROL_NOT_PROVEN);
    CHECK_EQ_U64(test, row->answered, 0);
}

static void t_work_that_goes_back_ends_the_proof_of_a_double(ctest_t *test) {
    begin(WORK);
    (void)faultbook_kit_repair(&g_book, SECOND, KIND, CHECK);
    CHECK_EQ_U64(test, faultbook_kit_double(&g_book, FIRST, SECOND), FAULTBOOK_YES);
    CHECK_EQ_U64(test, faultbook_find(&g_book, FIRST)->control, FAULTBOOK_CONTROL_PROVEN);
    CHECK_EQ_U64(test, faultbook_kit_back(&g_book, WORK), FAULTBOOK_YES);
    has_no_proof(test, FAULTBOOK_AS_DOUBLE);
    CHECK_EQ_U64(test, g_book.held, 1);
}

static void t_work_that_goes_back_ends_the_proof_of_a_fault_that_was_none(ctest_t *test) {
    begin(FIRST);
    CHECK_EQ_U64(test, faultbook_kit_none(&g_book, FIRST, YES), FAULTBOOK_YES);
    CHECK_EQ_U64(test, faultbook_kit_back(&g_book, FIRST), FAULTBOOK_YES);
    has_no_proof(test, FAULTBOOK_AS_NONE);
    (void)faultbook_kit_repair(&g_book, SECOND, KIND, CHECK);
    answer_and_prove(SECOND, FIRST);
    (void)faultbook_kit_land(&g_book, SECOND);
    (void)faultbook_kit_wait(&g_book, FIRST);
    (void)faultbook_kit_ended(&g_book, FIRST, FAULTBOOK_WORK_MAY_LAND);
    CHECK_EQ_U64(test, verdict(SECOND), FAULTBOOK_NOT_PROVEN);
    answer_and_prove(SECOND, FIRST);
    (void)faultbook_kit_land(&g_book, FIRST);
    (void)faultbook_kit_ended(&g_book, FIRST, FAULTBOOK_WORK_MAY_LAND);
    CHECK_EQ_U64(test, verdict(SECOND), FAULTBOOK_YES);
}

static void t_the_exception_holds_when_the_guard_is_taken_out(ctest_t *test) {
    begin(WORK);
    (void)faultbook_kit_excuse(&g_book, FIRST, YES, END);
    (void)faultbook_kit_close(&g_book, FIRST, NOW);
    CHECK_EQ_U64(test, faultbook_find(&g_book, FIRST)->how, FAULTBOOK_BY_CONTROL);
    (void)faultbook_kit_back(&g_book, WORK);
    (void)faultbook_kit_again(&g_book, FIRST, NOW);
    CHECK(test, faultbook_next_to_close(&g_book, NOW) == faultbook_find(&g_book, FIRST));
    CHECK_EQ_U64(test, faultbook_kit_close(&g_book, FIRST, NOW), FAULTBOOK_YES);
    CHECK_EQ_U64(test, faultbook_find(&g_book, FIRST)->how, FAULTBOOK_BY_EXCEPTION);
    (void)faultbook_kit_back(&g_book, FIRST);
    CHECK_EQ_U64(test, faultbook_find(&g_book, FIRST)->how, FAULTBOOK_BY_EXCEPTION);
    CHECK_EQ_U64(test, g_book.held, 1);
}

static void t_the_same_number_under_two_epochs_is_two_items(ctest_t *test) {
    faultbook_fact fact = faultbook_kit_opening(SECOND, 0);
    begin(WORK);
    fact.item = faultbook_kit_item(FIRST);
    CHECK_EQ_U64(test, faultbook_kit_try(&g_book, &fact), FAULTBOOK_FAULT_KNOWN);
    fact.item.epoch = 2;
    CHECK_EQ_U64(test, faultbook_kit_try(&g_book, &fact), FAULTBOOK_YES);
    CHECK_EQ_U64(test, faultbook_find_item(&g_book, fact.item)->fault, SECOND);
    fact.what = FAULTBOOK_WORK_WENT_BACK;
    CHECK_EQ_U64(test, faultbook_kit_try(&g_book, &fact), FAULTBOOK_YES);
    CHECK_EQ_U64(test, verdict(FIRST), FAULTBOOK_YES);
    fact.item = (faultbook_item){.seq = WORK, .cluster = 2, .epoch = 1};
    CHECK_EQ_U64(test, faultbook_kit_try(&g_book, &fact), FAULTBOOK_UNKNOWN_WORK);
}

CTEST_SUITE("faultbook_back",
            {"a_guard_that_is_taken_out_opens_the_fault_again", t_a_guard_that_is_taken_out_opens_the_fault_again},
            {"a_new_guard_after_the_old_one_was_taken_out_needs_its_landing", t_a_new_guard_after_the_old_one_was_taken_out_needs_its_landing},
            {"a_repair_made_again_has_no_proof", t_a_repair_made_again_has_no_proof},
            {"a_way_to_an_older_landing_counts_no_more", t_a_way_to_an_older_landing_counts_no_more},
            {"a_closed_item_still_waits_after_its_landing_was_taken_back", t_a_closed_item_still_waits_after_its_landing_was_taken_back},
            {"work_that_goes_back_ends_the_proof_of_a_double", t_work_that_goes_back_ends_the_proof_of_a_double},
            {"work_that_goes_back_ends_the_proof_of_a_fault_that_was_none", t_work_that_goes_back_ends_the_proof_of_a_fault_that_was_none},
            {"the_exception_holds_when_the_guard_is_taken_out", t_the_exception_holds_when_the_guard_is_taken_out},
            {"the_same_number_under_two_epochs_is_two_items", t_the_same_number_under_two_epochs_is_two_items})
