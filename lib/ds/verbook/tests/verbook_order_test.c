#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/base/core/str.h"
#include "lib/ds/verbook/tests/verbook_kit.h"
#include "lib/ds/verbook/verbook.h"

enum { STRANGER = 4, NEW = 9 };

static verbook *g_book;

static void begin(uint32_t versions) {
    g_book = verbook_kit_run(versions);
    verbook_kit_remember();
}

static void refused(ctest_t *test, verbook_rc answer, verbook_rc wanted) {
    CHECK_EQ_U64(test, answer, wanted);
    CHECK(test, verbook_kit_unchanged());
}

static verbook_rc give(const verbook_order *order) {
    return verbook_take_order(g_book, &verbook_kit_setup, order, verbook_kit_now());
}

static void t_an_unknown_sender_changes_nothing(ctest_t *test) {
    const verbook_setup nobody = {0};
    verbook_order order;
    begin(2);
    order = verbook_kit_order(NEW, NEW);
    order.sender = STRANGER;
    refused(test, give(&order), VERBOOK_UNKNOWN_SENDER);
    order.sender = 0;
    refused(test, give(&order), VERBOOK_UNKNOWN_SENDER);
    order.sender = VERBOOK_KIT_SENDER;
    refused(test, verbook_take_order(g_book, &nobody, &order, verbook_kit_now()), VERBOOK_UNKNOWN_SENDER);
    CHECK_EQ_U64(test, give(&order), VERBOOK_DONE);
}

static void t_an_old_order_number_changes_nothing(ctest_t *test) {
    begin(2);
    refused(test, verbook_kit_take(NEW, 0), VERBOOK_OLD_NUMBER);
    refused(test, verbook_kit_take(NEW, 1), VERBOOK_OLD_NUMBER);
    refused(test, verbook_kit_take(NEW, 2), VERBOOK_OLD_NUMBER);
    CHECK_EQ_U64(test, verbook_kit_take(NEW, 5), VERBOOK_DONE);
    verbook_kit_remember();
    refused(test, verbook_kit_take(NEW + 1, 5), VERBOOK_OLD_NUMBER);
    refused(test, verbook_kit_take(NEW + 1, 4), VERBOOK_OLD_NUMBER);
    CHECK_EQ_U64(test, verbook_kit_take(NEW + 1, UINT64_MAX), VERBOOK_DONE);
}

static void t_a_file_that_is_not_here_and_whole_does_not_come_in(ctest_t *test) {
    verbook_order order;
    begin(2);
    order = verbook_kit_order(NEW, NEW);
    order.file = VERBOOK_FILE_MISSING;
    refused(test, give(&order), VERBOOK_NOT_HERE);
    order.file = VERBOOK_FILE_DAMAGED;
    refused(test, give(&order), VERBOOK_NOT_WHOLE);
}

static void t_the_newest_waiting_version_replaces_the_older_one(ctest_t *test) {
    begin(2);
    CHECK_EQ_U64(test, verbook_kit_take(3, 3), VERBOOK_DONE);
    CHECK_EQ_U64(test, verbook_kit_take(4, 4), VERBOOK_DONE);
    CHECK_EQ_U64(test, verbook_kit_version(VERBOOK_WAITING), 4);
    CHECK_EQ_U64(test, g_book->count, 3);
    CHECK(test, verbook_kit_may_delete(3));
    CHECK(test, !verbook_kit_may_delete(4));
    CHECK_EQ_U64(test, verbook_kit_start(), VERBOOK_DONE);
    CHECK_EQ_U64(test, verbook_kit_version(VERBOOK_CURRENT), 4);
    CHECK_EQ_U64(test, verbook_kit_version(VERBOOK_WAITING), 0);
    verbook_kit_remember();
    refused(test, verbook_kit_start(), VERBOOK_NOTHING_WAITS);
}

static void t_the_version_that_runs_is_not_ordered_again(ctest_t *test) {
    begin(2);
    refused(test, verbook_kit_take(2, NEW), VERBOOK_RUNS_ALREADY);
}

static void t_an_earlier_version_waits_and_can_still_be_gone_back_to(ctest_t *test) {
    begin(2);
    CHECK_EQ_U64(test, verbook_kit_take(1, 3), VERBOOK_DONE);
    CHECK_EQ_U64(test, verbook_kit_take(3, 4), VERBOOK_DONE);
    CHECK_EQ_U64(test, verbook_kit_version(VERBOOK_EARLIER), 1);
    CHECK(test, !verbook_kit_may_delete(1));
    CHECK_EQ_U64(test, verbook_kit_take(1, 5), VERBOOK_DONE);
    CHECK_EQ_U64(test, verbook_kit_start(), VERBOOK_DONE);
    CHECK_EQ_U64(test, verbook_kit_version(VERBOOK_CURRENT), 1);
    CHECK_EQ_U64(test, g_book->count, 2);
    CHECK_EQ_U64(test, verbook_kit_back(0), VERBOOK_DONE);
    CHECK_EQ_U64(test, verbook_kit_version(VERBOOK_CURRENT), 2);
}

static void t_the_last_five_are_kept_and_no_sixth(ctest_t *test) {
    begin(6);
    for (uint32_t version = 1; version <= 6; version++) CHECK(test, !verbook_kit_may_delete(version));
    CHECK_EQ_U64(test, verbook_kit_take(7, 7), VERBOOK_DONE);
    CHECK(test, !verbook_kit_may_delete(7));
    CHECK(test, !verbook_kit_may_delete(1));
    CHECK_EQ_U64(test, verbook_kit_start(), VERBOOK_DONE);
    CHECK(test, verbook_kit_may_delete(1));
    for (uint32_t version = 2; version <= 7; version++) CHECK(test, !verbook_kit_may_delete(version));
    CHECK(test, verbook_kit_may_delete(NEW));
}

static void t_a_row_tells_when_it_came_and_by_which_order(ctest_t *test) {
    verbook_order order;
    begin(0);
    order = verbook_kit_order(1, 3);
    CHECK_EQ_U64(test, verbook_take_order(g_book, &verbook_kit_setup, &order, VERBOOK_KIT_NOW + 99), VERBOOK_DONE);
    CHECK_EQ_U64(test, verbook_first(g_book, VERBOOK_WAITING)->number, 3);
    CHECK_EQ_U64(test, verbook_first(g_book, VERBOOK_WAITING)->arrived_s, VERBOOK_KIT_NOW + 99);
    CHECK_EQ_U64(test, verbook_first(g_book, VERBOOK_WAITING)->in_spite_of_person, 0);
}

static void refuse_reason(ctest_t *test, verbook_order order, const char *reason, uint64_t person) {
    order.in_spite_of_person = person;
    order.in_spite_of_reason = core_str_from_cstr(reason);
    refused(test, give(&order), VERBOOK_INCOMPLETE);
}

static void t_in_spite_of_needs_a_person_and_a_reason(ctest_t *test) {
    static const char longest[] = "12345678901234567890123456789012345678901234567890123456789";
    static const char too_long[] = "123456789012345678901234567890123456789012345678901234567890";
    verbook_order order;
    begin(2);
    order = verbook_kit_order(3, 3);
    refuse_reason(test, order, "a repair", 0);
    refuse_reason(test, order, "", VERBOOK_KIT_PERSON);
    refuse_reason(test, order, " a repair", VERBOOK_KIT_PERSON);
    refuse_reason(test, order, "a\nrepair", VERBOOK_KIT_PERSON);
    refuse_reason(test, order, "a\x7frepair", VERBOOK_KIT_PERSON);
    refuse_reason(test, order, too_long, VERBOOK_KIT_PERSON);
    order.in_spite_of_person = VERBOOK_KIT_PERSON;
    order.in_spite_of_reason = core_str_from_cstr(longest);
    CHECK_EQ_U64(test, give(&order), VERBOOK_DONE);
    CHECK_EQ_U64(test, verbook_kit_start(), VERBOOK_DONE);
    CHECK_EQ_U64(test, verbook_first(g_book, VERBOOK_CURRENT)->in_spite_of_person, VERBOOK_KIT_PERSON);
    CHECK_EQ_STR(test, verbook_first(g_book, VERBOOK_CURRENT)->in_spite_of_reason, longest);
}

static void t_a_full_table_refuses_new_versions_but_still_goes_back(ctest_t *test) {
    begin(2);
    for (uint32_t version = 0; g_book->count < VERBOOK_ROWS; version++) (void)verbook_kit_bar(1000 + version);
    verbook_kit_remember();
    refused(test, verbook_kit_take(3, 3), VERBOOK_FULL);
    refused(test, verbook_kit_bar(3), VERBOOK_FULL);
    CHECK_EQ_U64(test, verbook_kit_bar(2), VERBOOK_DONE);
    CHECK_EQ_U64(test, verbook_kit_version(VERBOOK_CURRENT), 1);
}

static void t_the_last_free_row_is_used_and_its_version_replaced(ctest_t *test) {
    begin(2);
    for (uint32_t version = 0; g_book->count < VERBOOK_ROWS - 1; version++) (void)verbook_kit_bar(1000 + version);
    CHECK_EQ_U64(test, verbook_kit_take(3, 3), VERBOOK_DONE);
    CHECK_EQ_U64(test, g_book->count, VERBOOK_ROWS);
    CHECK_EQ_U64(test, verbook_kit_take(4, 4), VERBOOK_DONE);
    CHECK_EQ_U64(test, verbook_kit_start(), VERBOOK_DONE);
    CHECK_EQ_U64(test, verbook_kit_version(VERBOOK_CURRENT), 4);
}

CTEST_SUITE("verbook_order",
            {"an_unknown_sender_changes_nothing", t_an_unknown_sender_changes_nothing},
            {"an_old_order_number_changes_nothing", t_an_old_order_number_changes_nothing},
            {"a_file_that_is_not_here_and_whole_does_not_come_in", t_a_file_that_is_not_here_and_whole_does_not_come_in},
            {"the_newest_waiting_version_replaces_the_older_one", t_the_newest_waiting_version_replaces_the_older_one},
            {"the_version_that_runs_is_not_ordered_again", t_the_version_that_runs_is_not_ordered_again},
            {"an_earlier_version_waits_and_can_still_be_gone_back_to", t_an_earlier_version_waits_and_can_still_be_gone_back_to},
            {"the_last_five_are_kept_and_no_sixth", t_the_last_five_are_kept_and_no_sixth},
            {"a_row_tells_when_it_came_and_by_which_order", t_a_row_tells_when_it_came_and_by_which_order},
            {"in_spite_of_needs_a_person_and_a_reason", t_in_spite_of_needs_a_person_and_a_reason},
            {"a_full_table_refuses_new_versions_but_still_goes_back", t_a_full_table_refuses_new_versions_but_still_goes_back},
            {"the_last_free_row_is_used_and_its_version_replaced", t_the_last_free_row_is_used_and_its_version_replaced})
