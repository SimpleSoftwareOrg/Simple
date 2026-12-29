#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/faultbook/faultbook.h"
#include "lib/ds/faultbook/tests/faultbook_kit.h"

enum { FIRST = 1, SECOND = 2, WORK = 500, OTHER_WORK = 501, KIND = FAULTBOOK_KIT_KIND, CHECK = FAULTBOOK_KIT_CHECK };
enum { YES = FAULTBOOK_KIT_ANSWER_YES };

static const uint64_t NOW = FAULTBOOK_KIT_NOW;
static faultbook g_book;

static uint32_t verdict(uint64_t fault) {
    return faultbook_may_close(&g_book, fault, NOW);
}

static void begin(uint64_t made_in) {
    memset(&g_book, 0, sizeof g_book);
    (void)faultbook_kit_repair(&g_book, FIRST, KIND, CHECK);
    (void)faultbook_kit_choose_in(&g_book, FIRST, CHECK, made_in);
    (void)faultbook_kit_prove(&g_book, FIRST, CHECK);
}

static void t_proven_before_the_landing_stays_open(ctest_t *test) {
    begin(FIRST);
    CHECK_EQ_U64(test, faultbook_kit_close(&g_book, FIRST, NOW), FAULTBOOK_NOT_LANDED);
    CHECK_EQ_U64(test, faultbook_kit_item_fact(&g_book, FAULTBOOK_ITEM_GOES_TO_LANDING, FIRST), FAULTBOOK_YES);
    CHECK_EQ_U64(test, faultbook_kit_close(&g_book, FIRST, NOW), FAULTBOOK_NOT_LANDED);
    CHECK_EQ_U64(test, faultbook_kit_wait(&g_book, FIRST), FAULTBOOK_YES);
    CHECK_EQ_U64(test, faultbook_kit_close(&g_book, FIRST, NOW), FAULTBOOK_YES);
}

static void t_a_guard_of_another_item_closes_after_its_landing(ctest_t *test) {
    begin(WORK);
    CHECK_EQ_U64(test, faultbook_kit_land(&g_book, FIRST), FAULTBOOK_YES);
    CHECK_EQ_U64(test, faultbook_kit_close(&g_book, FIRST, NOW), FAULTBOOK_NOT_LANDED);
    CHECK_EQ_U64(test, faultbook_kit_ended(&g_book, OTHER_WORK, FAULTBOOK_WORK_ALWAYS_LANDS), FAULTBOOK_UNKNOWN_WORK);
    CHECK_EQ_U64(test, faultbook_kit_close(&g_book, FIRST, NOW), FAULTBOOK_NOT_LANDED);
    CHECK_EQ_U64(test, faultbook_kit_ended(&g_book, WORK, FAULTBOOK_WORK_ALWAYS_LANDS), FAULTBOOK_YES);
    CHECK_EQ_U64(test, faultbook_kit_close(&g_book, FIRST, NOW), FAULTBOOK_YES);
    CHECK_EQ_U64(test, faultbook_find(&g_book, FIRST)->how, FAULTBOOK_BY_CONTROL);
}

static void ends_without_a_landing(ctest_t *test, faultbook_work work) {
    begin(WORK);
    (void)faultbook_kit_wait(&g_book, FIRST);
    CHECK_EQ_U64(test, faultbook_kit_ended(&g_book, WORK, work), FAULTBOOK_YES);
    CHECK_EQ_U64(test, verdict(FIRST), FAULTBOOK_NOT_PROVEN);
    CHECK_EQ_U64(test, faultbook_find(&g_book, FIRST)->answer, FAULTBOOK_NO_ANSWER);
    CHECK_EQ_U64(test, faultbook_kit_prove(&g_book, FIRST, CHECK), FAULTBOOK_NOTHING_CHOSEN);
}

static void t_only_work_that_lands_carries_a_guard(ctest_t *test) {
    ends_without_a_landing(test, FAULTBOOK_WORK_NEVER_LANDS);
    ends_without_a_landing(test, FAULTBOOK_WORK_MAY_LAND);
    ends_without_a_landing(test, (faultbook_work)(FAULTBOOK_WORK_MAY_LAND + 1));
}

static void t_a_guard_that_is_dropped_before_it_lands_closes_nothing(ctest_t *test) {
    begin(WORK);
    (void)faultbook_kit_wait(&g_book, FIRST);
    CHECK_EQ_U64(test, faultbook_kit_dropped(&g_book, WORK, FAULTBOOK_WORK_ALWAYS_LANDS), FAULTBOOK_YES);
    CHECK_EQ_U64(test, verdict(FIRST), FAULTBOOK_NOT_PROVEN);
    begin(FIRST);
    CHECK_EQ_U64(test, faultbook_kit_dropped(&g_book, FIRST, FAULTBOOK_WORK_MAY_LAND), FAULTBOOK_YES);
    CHECK_EQ_U64(test, faultbook_find(&g_book, FIRST)->turn, FAULTBOOK_ITEM_ENDED);
    CHECK_EQ_U64(test, verdict(FIRST), FAULTBOOK_NOT_PROVEN);
}

static void t_an_incident_that_landed_carries_the_guard_of_another_fault(ctest_t *test) {
    begin(SECOND);
    (void)faultbook_kit_wait(&g_book, FIRST);
    (void)faultbook_kit_open(&g_book, SECOND, 0);
    (void)faultbook_kit_land(&g_book, SECOND);
    CHECK_EQ_U64(test, verdict(FIRST), FAULTBOOK_NOT_LANDED);
    CHECK_EQ_U64(test, faultbook_kit_ended(&g_book, SECOND, FAULTBOOK_WORK_MAY_LAND), FAULTBOOK_YES);
    CHECK_EQ_U64(test, verdict(FIRST), FAULTBOOK_YES);
}

static void t_an_item_that_waits_without_a_landing_has_no_guard(ctest_t *test) {
    begin(FIRST);
    CHECK_EQ_U64(test, faultbook_kit_wait(&g_book, FIRST), FAULTBOOK_YES);
    CHECK_EQ_U64(test, verdict(FIRST), FAULTBOOK_NOT_PROVEN);
    CHECK_EQ_U64(test, faultbook_kit_prove(&g_book, FIRST, CHECK), FAULTBOOK_NOTHING_CHOSEN);
    begin(WORK);
    (void)faultbook_kit_wait(&g_book, FIRST);
    CHECK_EQ_U64(test, verdict(FIRST), FAULTBOOK_NOT_LANDED);
}

static void t_a_proof_after_the_landing_closes(ctest_t *test) {
    begin(FIRST);
    (void)faultbook_kit_land(&g_book, FIRST);
    (void)faultbook_kit_choose_in(&g_book, FIRST, CHECK, WORK);
    (void)faultbook_kit_ended(&g_book, WORK, FAULTBOOK_WORK_ALWAYS_LANDS);
    CHECK_EQ_U64(test, verdict(FIRST), FAULTBOOK_NOT_PROVEN);
    (void)faultbook_kit_prove(&g_book, FIRST, CHECK);
    CHECK_EQ_U64(test, verdict(FIRST), FAULTBOOK_YES);
}

static uint32_t end_the_wished_work(uint64_t item) {
    faultbook_fact fact = {.what = FAULTBOOK_WORK_ENDED, .fault = FIRST, .item = faultbook_kit_item(item), .done = true};
    fact.work = FAULTBOOK_WORK_ALWAYS_LANDS;
    return faultbook_kit_try(&g_book, &fact);
}

static void t_a_guard_that_was_wished_for_may_land_before_its_answer(ctest_t *test) {
    memset(&g_book, 0, sizeof g_book);
    (void)faultbook_kit_open(&g_book, FIRST, 0);
    (void)faultbook_kit_kind(&g_book, FIRST, KIND);
    (void)faultbook_kit_wait(&g_book, FIRST);
    CHECK_EQ_U64(test, end_the_wished_work(WORK), FAULTBOOK_YES);
    (void)faultbook_kit_choose_in(&g_book, FIRST, CHECK, WORK);
    (void)faultbook_kit_prove(&g_book, FIRST, CHECK);
    CHECK_EQ_U64(test, verdict(FIRST), FAULTBOOK_YES);
    (void)faultbook_kit_choose_in(&g_book, FIRST, CHECK, OTHER_WORK);
    (void)faultbook_kit_prove(&g_book, FIRST, CHECK);
    CHECK_EQ_U64(test, verdict(FIRST), FAULTBOOK_NOT_LANDED);
    CHECK_EQ_U64(test, end_the_wished_work(WORK + 2), FAULTBOOK_UNKNOWN_WORK);
    CHECK_EQ_U64(test, faultbook_find(&g_book, FIRST)->guard_in.seq, WORK);
}

static void t_nothing_closes_while_the_item_is_at_work(ctest_t *test) {
    begin(WORK);
    (void)faultbook_kit_ended(&g_book, WORK, FAULTBOOK_WORK_ALWAYS_LANDS);
    CHECK_EQ_U64(test, faultbook_kit_close(&g_book, FIRST, NOW), FAULTBOOK_NOBODY_WAITS);
    CHECK_EQ_U64(test, faultbook_kit_dropped(&g_book, FIRST, FAULTBOOK_WORK_MAY_LAND), FAULTBOOK_YES);
    CHECK_EQ_U64(test, verdict(FIRST), FAULTBOOK_YES);
    (void)faultbook_kit_open(&g_book, SECOND, 0);
    (void)faultbook_kit_excuse(&g_book, SECOND, YES, NOW + 1);
    CHECK_EQ_U64(test, faultbook_kit_close(&g_book, SECOND, NOW), FAULTBOOK_NOBODY_WAITS);
    (void)faultbook_kit_wait(&g_book, SECOND);
    CHECK_EQ_U64(test, faultbook_kit_close(&g_book, SECOND, NOW), FAULTBOOK_YES);
}

static void t_a_word_about_unknown_work_is_refused(ctest_t *test) {
    begin(WORK);
    CHECK_EQ_U64(test, faultbook_kit_wait(&g_book, SECOND), FAULTBOOK_UNKNOWN_WORK);
    CHECK_EQ_U64(test, faultbook_kit_item_fact(&g_book, FAULTBOOK_ITEM_GOES_TO_LANDING, WORK), FAULTBOOK_UNKNOWN_WORK);
    CHECK_EQ_U64(test, faultbook_kit_back(&g_book, OTHER_WORK), FAULTBOOK_UNKNOWN_WORK);
    CHECK_EQ_U64(test, faultbook_kit_back(&g_book, 0), FAULTBOOK_INCOMPLETE);
    CHECK_EQ_U64(test, faultbook_kit_ended(&g_book, 0, FAULTBOOK_WORK_ALWAYS_LANDS), FAULTBOOK_INCOMPLETE);
}

CTEST_SUITE("faultbook_landing",
            {"proven_before_the_landing_stays_open", t_proven_before_the_landing_stays_open},
            {"a_guard_of_another_item_closes_after_its_landing", t_a_guard_of_another_item_closes_after_its_landing},
            {"only_work_that_lands_carries_a_guard", t_only_work_that_lands_carries_a_guard},
            {"a_guard_that_is_dropped_before_it_lands_closes_nothing", t_a_guard_that_is_dropped_before_it_lands_closes_nothing},
            {"an_incident_that_landed_carries_the_guard_of_another_fault", t_an_incident_that_landed_carries_the_guard_of_another_fault},
            {"an_item_that_waits_without_a_landing_has_no_guard", t_an_item_that_waits_without_a_landing_has_no_guard},
            {"a_proof_after_the_landing_closes", t_a_proof_after_the_landing_closes},
            {"a_guard_that_was_wished_for_may_land_before_its_answer", t_a_guard_that_was_wished_for_may_land_before_its_answer},
            {"nothing_closes_while_the_item_is_at_work", t_nothing_closes_while_the_item_is_at_work},
            {"a_word_about_unknown_work_is_refused", t_a_word_about_unknown_work_is_refused})
