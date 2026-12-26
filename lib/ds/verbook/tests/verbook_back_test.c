#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/verbook/tests/verbook_kit.h"
#include "lib/ds/verbook/verbook.h"

static verbook *g_book;

static void refused(ctest_t *test, verbook_rc answer, verbook_rc wanted) {
    CHECK_EQ_U64(test, answer, wanted);
    CHECK(test, verbook_kit_unchanged());
}

static void begin(uint32_t versions) {
    g_book = verbook_kit_run(versions);
    verbook_kit_remember();
}

static void go_back(ctest_t *test, uint32_t version, uint32_t wanted) {
    CHECK_EQ_U64(test, verbook_kit_back(version), VERBOOK_DONE);
    CHECK_EQ_U64(test, verbook_kit_version(VERBOOK_CURRENT), wanted);
    verbook_kit_remember();
}

static void bring(ctest_t *test, uint32_t version, uint64_t number) {
    CHECK_EQ_U64(test, verbook_kit_take(version, number), VERBOOK_DONE);
    CHECK_EQ_U64(test, verbook_kit_start(), VERBOOK_DONE);
    CHECK_EQ_U64(test, verbook_kit_version(VERBOOK_CURRENT), version);
    verbook_kit_remember();
}

static void t_the_next_order_does_not_bring_the_bad_version_back(ctest_t *test) {
    begin(3);
    go_back(test, 0, 2);
    refused(test, verbook_kit_take(3, 4), VERBOOK_HELD);
    bring(test, 4, 5);
    refused(test, verbook_kit_take(3, 6), VERBOOK_HELD);
    CHECK_EQ_U64(test, verbook_lift_hold(g_book, VERBOOK_KIT_PERSON), VERBOOK_DONE);
    bring(test, 3, 6);
}

static void t_what_was_ordered_before_the_going_back_stays_out(ctest_t *test) {
    verbook_order late;
    begin(2);
    late = verbook_kit_order(4, 4);
    CHECK_EQ_U64(test, verbook_kit_take(3, 3), VERBOOK_DONE);
    late.ordered_s = verbook_kit_now();
    CHECK_EQ_U64(test, verbook_go_back(g_book, NULL, late.ordered_s), VERBOOK_DONE);
    verbook_kit_remember();
    refused(test, verbook_kit_start(), VERBOOK_HELD);
    refused(test, verbook_take_order(g_book, &verbook_kit_setup, &late, verbook_kit_now()), VERBOOK_HELD);
    late.ordered_s++;
    CHECK_EQ_U64(test, verbook_take_order(g_book, &verbook_kit_setup, &late, verbook_kit_now()), VERBOOK_DONE);
    CHECK_EQ_U64(test, verbook_kit_start(), VERBOOK_DONE);
}

static void t_a_waiting_version_may_start_after_the_hold(ctest_t *test) {
    begin(2);
    CHECK_EQ_U64(test, verbook_kit_take(3, 3), VERBOOK_DONE);
    go_back(test, 0, 1);
    refused(test, verbook_kit_start(), VERBOOK_HELD);
    CHECK_EQ_U64(test, verbook_lift_hold(g_book, VERBOOK_KIT_PERSON), VERBOOK_DONE);
    CHECK_EQ_U64(test, verbook_kit_start(), VERBOOK_DONE);
    CHECK_EQ_U64(test, verbook_kit_version(VERBOOK_CURRENT), 3);
}

static void t_only_a_person_lifts_the_hold(ctest_t *test) {
    begin(2);
    refused(test, verbook_lift_hold(g_book, VERBOOK_KIT_PERSON), VERBOOK_IS_SO_ALREADY);
    go_back(test, 0, 1);
    refused(test, verbook_lift_hold(g_book, 0), VERBOOK_NO_PERSON);
    refused(test, verbook_kit_take(2, 3), VERBOOK_HELD);
}

static void t_a_clock_set_back_does_not_shorten_the_hold(ctest_t *test) {
    verbook_order order;
    begin(3);
    CHECK_EQ_U64(test, verbook_go_back(g_book, NULL, VERBOOK_KIT_NOW + 5000), VERBOOK_DONE);
    CHECK_EQ_U64(test, verbook_go_back(g_book, NULL, VERBOOK_KIT_NOW - 5000), VERBOOK_DONE);
    verbook_kit_remember();
    order = verbook_kit_order(4, 4);
    order.ordered_s = VERBOOK_KIT_NOW + 5000;
    refused(test, verbook_take_order(g_book, &verbook_kit_setup, &order, VERBOOK_KIT_NOW), VERBOOK_HELD);
}

static void t_without_a_right_clock_every_order_is_held(ctest_t *test) {
    static const uint64_t no_times[] = {0, 946771199, 4102358400, UINT64_MAX};
    for (uint32_t index = 0; index < sizeof no_times / sizeof no_times[0]; index++) {
        verbook_order late;
        begin(3);
        late = verbook_kit_order(4, 4);
        late.ordered_s = UINT64_MAX;
        CHECK_EQ_U64(test, verbook_go_back(g_book, NULL, no_times[index]), VERBOOK_DONE);
        verbook_kit_remember();
        refused(test, verbook_take_order(g_book, &verbook_kit_setup, &late, verbook_kit_now()), VERBOOK_HELD);
        refused(test, verbook_kit_take(5, 5), VERBOOK_HELD);
        go_back(test, 0, 1);
        refused(test, verbook_kit_take(5, 5), VERBOOK_HELD);
        CHECK_EQ_U64(test, verbook_lift_hold(g_book, VERBOOK_KIT_PERSON), VERBOOK_DONE);
        bring(test, 5, 5);
    }
}

static void t_going_back_again_never_goes_in_circles(ctest_t *test) {
    begin(4);
    go_back(test, 0, 3);
    go_back(test, 0, 2);
    go_back(test, 0, 1);
    refused(test, verbook_kit_back(0), VERBOOK_NOTHING_BEFORE);
    CHECK_EQ_U64(test, verbook_lift_hold(g_book, VERBOOK_KIT_PERSON), VERBOOK_DONE);
    verbook_kit_remember();
    refused(test, verbook_kit_back(0), VERBOOK_NOTHING_BEFORE);
}

static void t_a_named_version_takes_all_after_it_back(ctest_t *test) {
    begin(6);
    refused(test, verbook_kit_back(6), VERBOOK_RUNS_ALREADY);
    refused(test, verbook_kit_back(9), VERBOOK_NOT_KEPT);
    go_back(test, 3, 3);
    refused(test, verbook_kit_back(4), VERBOOK_WAS_TAKEN_BACK);
    refused(test, verbook_kit_back(6), VERBOOK_WAS_TAKEN_BACK);
    refused(test, verbook_kit_take(5, 7), VERBOOK_HELD);
    go_back(test, 0, 2);
    bring(test, 7, 7);
    go_back(test, 0, 2);
    go_back(test, 1, 1);
}

static void t_the_oldest_of_the_last_five_can_be_named(ctest_t *test) {
    begin(7);
    refused(test, verbook_kit_back(1), VERBOOK_NOT_KEPT);
    go_back(test, 2, 2);
}

static void t_nothing_before_the_first_version(ctest_t *test) {
    begin(0);
    refused(test, verbook_kit_back(0), VERBOOK_NOTHING_BEFORE);
    begin(1);
    refused(test, verbook_kit_back(0), VERBOOK_NOTHING_BEFORE);
}

static void t_bad_versions_do_not_push_the_good_one_out(ctest_t *test) {
    begin(2);
    for (uint32_t version = 3; version <= 12; version++) {
        bring(test, version, version);
        CHECK(test, !verbook_kit_may_delete(1));
        go_back(test, 0, 2);
    }
    CHECK(test, verbook_kit_may_delete(3));
    CHECK(test, !verbook_kit_may_delete(12));
    go_back(test, 0, 1);
}

static void t_a_bad_version_stays_out_also_when_its_file_is_gone(ctest_t *test) {
    begin(2);
    for (uint32_t version = 3; version <= 12; version++) {
        bring(test, version, version);
        go_back(test, 0, 2);
    }
    CHECK_EQ_U64(test, verbook_kit_version(VERBOOK_REMEMBERED), 3);
    refused(test, verbook_kit_back(3), VERBOOK_WAS_TAKEN_BACK);
    refused(test, verbook_kit_take(3, 13), VERBOOK_HELD);
    CHECK_EQ_U64(test, verbook_lift_hold(g_book, VERBOOK_KIT_PERSON), VERBOOK_DONE);
    CHECK_EQ_U64(test, verbook_kit_version(VERBOOK_REMEMBERED), 0);
    CHECK_EQ_U64(test, g_book->count, 6);
    bring(test, 13, 13);
    CHECK_EQ_U64(test, verbook_kit_version(VERBOOK_REMEMBERED), 0);
    CHECK_EQ_U64(test, g_book->count, 6);
    go_back(test, 0, 2);
    bring(test, 3, 14);
}

static void t_a_waiting_order_for_the_target_is_done_by_going_back(ctest_t *test) {
    begin(2);
    CHECK_EQ_U64(test, verbook_kit_take(1, 3), VERBOOK_DONE);
    go_back(test, 0, 1);
    CHECK_EQ_U64(test, verbook_kit_version(VERBOOK_WAITING), 0);
    CHECK_EQ_U64(test, g_book->count, 2);
}

static void t_a_barred_version_never_comes_in_again(ctest_t *test) {
    begin(3);
    CHECK_EQ_U64(test, verbook_kit_bar(2), VERBOOK_DONE);
    CHECK_EQ_U64(test, verbook_kit_bar(8), VERBOOK_DONE);
    CHECK(test, verbook_kit_may_delete(2));
    verbook_kit_remember();
    refused(test, verbook_kit_take(2, 4), VERBOOK_IS_BARRED);
    refused(test, verbook_kit_take(8, 4), VERBOOK_IS_BARRED);
    refused(test, verbook_kit_back(2), VERBOOK_IS_BARRED);
    refused(test, verbook_kit_bar(2), VERBOOK_IS_SO_ALREADY);
    CHECK_EQ_U64(test, verbook_kit_version(VERBOOK_CURRENT), 3);
    CHECK_EQ_U64(test, g_book->hold.number, 0);
    go_back(test, 0, 1);
    CHECK_EQ_U64(test, verbook_lift_hold(g_book, VERBOOK_KIT_PERSON), VERBOOK_DONE);
    verbook_kit_remember();
    refused(test, verbook_kit_take(2, 4), VERBOOK_IS_BARRED);
}

static void t_a_barred_version_no_longer_waits(ctest_t *test) {
    begin(2);
    CHECK_EQ_U64(test, verbook_kit_take(3, 3), VERBOOK_DONE);
    CHECK_EQ_U64(test, verbook_kit_bar(3), VERBOOK_DONE);
    verbook_kit_remember();
    refused(test, verbook_kit_start(), VERBOOK_NOTHING_WAITS);
    CHECK_EQ_U64(test, verbook_kit_take(1, 4), VERBOOK_DONE);
    CHECK_EQ_U64(test, verbook_kit_bar(1), VERBOOK_DONE);
    CHECK(test, verbook_kit_may_delete(1));
    verbook_kit_remember();
    refused(test, verbook_kit_start(), VERBOOK_NOTHING_WAITS);
}

static void t_the_current_one_is_barred_only_with_a_version_to_go_to(ctest_t *test) {
    begin(1);
    refused(test, verbook_kit_bar(1), VERBOOK_NOTHING_BEFORE);
    begin(3);
    CHECK_EQ_U64(test, verbook_kit_bar(3), VERBOOK_DONE);
    CHECK_EQ_U64(test, verbook_kit_version(VERBOOK_CURRENT), 2);
    CHECK_EQ_U64(test, verbook_kit_version(VERBOOK_BARRED), 3);
    CHECK_EQ_U64(test, g_book->hold.number, 3);
    CHECK_EQ_U64(test, verbook_kit_bar(2), VERBOOK_DONE);
    verbook_kit_remember();
    refused(test, verbook_kit_bar(1), VERBOOK_NOTHING_BEFORE);
}

static void t_the_current_one_is_barred_while_its_target_waits(ctest_t *test) {
    begin(2);
    CHECK_EQ_U64(test, verbook_kit_bar(9), VERBOOK_DONE);
    CHECK_EQ_U64(test, verbook_kit_take(1, 3), VERBOOK_DONE);
    CHECK_EQ_U64(test, verbook_kit_bar(2), VERBOOK_DONE);
    CHECK_EQ_U64(test, verbook_kit_version(VERBOOK_CURRENT), 1);
    CHECK_EQ_U64(test, verbook_kit_bar(2), VERBOOK_IS_SO_ALREADY);
    CHECK_EQ_U64(test, g_book->count, 3);
}

CTEST_SUITE("verbook_back",
            {"the_next_order_does_not_bring_the_bad_version_back", t_the_next_order_does_not_bring_the_bad_version_back},
            {"what_was_ordered_before_the_going_back_stays_out", t_what_was_ordered_before_the_going_back_stays_out},
            {"a_waiting_version_may_start_after_the_hold", t_a_waiting_version_may_start_after_the_hold},
            {"only_a_person_lifts_the_hold", t_only_a_person_lifts_the_hold},
            {"a_clock_set_back_does_not_shorten_the_hold", t_a_clock_set_back_does_not_shorten_the_hold},
            {"without_a_right_clock_every_order_is_held", t_without_a_right_clock_every_order_is_held},
            {"going_back_again_never_goes_in_circles", t_going_back_again_never_goes_in_circles},
            {"a_named_version_takes_all_after_it_back", t_a_named_version_takes_all_after_it_back},
            {"the_oldest_of_the_last_five_can_be_named", t_the_oldest_of_the_last_five_can_be_named},
            {"nothing_before_the_first_version", t_nothing_before_the_first_version},
            {"bad_versions_do_not_push_the_good_one_out", t_bad_versions_do_not_push_the_good_one_out},
            {"a_bad_version_stays_out_also_when_its_file_is_gone", t_a_bad_version_stays_out_also_when_its_file_is_gone},
            {"a_waiting_order_for_the_target_is_done_by_going_back", t_a_waiting_order_for_the_target_is_done_by_going_back},
            {"a_barred_version_never_comes_in_again", t_a_barred_version_never_comes_in_again},
            {"a_barred_version_no_longer_waits", t_a_barred_version_no_longer_waits},
            {"the_current_one_is_barred_only_with_a_version_to_go_to", t_the_current_one_is_barred_only_with_a_version_to_go_to},
            {"the_current_one_is_barred_while_its_target_waits", t_the_current_one_is_barred_while_its_target_waits})
