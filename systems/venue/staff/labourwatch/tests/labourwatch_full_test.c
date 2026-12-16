#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/front/notify/catalog/tests/full_list_kit.h"
#include "systems/venue/staff/labourwatch/tests/labourwatch_bench.h"

static bool finding_open(void) {
    return labourwatch_bench_scene() && bench_short_rest();
}

static const unsigned char *raised(void) {
    ev_head head;
    const unsigned char *payload = NULL;
    return labourwatch_bench_output(VENUE_FOREIGN_NOTIFY_RAISE, 0, &head, &payload) ? payload : NULL;
}

static uint32_t wake_s(void) {
    return bench_raises()->wake_s;
}

static uint32_t until_s(void) {
    return bench_raises()->full_until_s;
}

static const void *book(void) {
    return bench_raises();
}

static int64_t from_s(void) {
    return bench_noon("2026-11-24");
}

static const full_list_raiser raiser = {.open = finding_open, .step = labourwatch_bench_step, .raised = raised, .wake_s = wake_s,
                                        .until_s = until_s, .start = labourwatch_bench_start, .kit = labourwatch_bench_kit, .from_s = from_s,
                                        .book = book, .book_bytes = sizeof(labourwatch_raises),
                                        .wake_offset = offsetof(labourwatch_raises, wake_s), .until_offset = offsetof(labourwatch_raises, full_until_s),
                                        .tick_kind = STAFF_CLOCK_TICK, .rejected_kind = VENUE_FOREIGN_NOTIFY_REJECTED,
                                        .opened_kind = VENUE_FOREIGN_NOTIFY_OPENED};

static void t_a_full_list_gets_at_most_one_attempt_an_hour(ctest_t *test) {
    CHECK_EQ_U64(test, full_list_at_most_hourly(&raiser), 0);
}

static void t_a_waiting_finding_is_raised_once_within_an_hour_of_room(ctest_t *test) {
    CHECK_EQ_U64(test, full_list_raised_once_with_room(&raiser), 0);
}

static void t_any_other_rejection_is_tried_again_at_once(ctest_t *test) {
    CHECK_EQ_U64(test, full_list_other_reasons_wait_not(&raiser), 0);
}

static void t_the_wait_survives_a_restart(ctest_t *test) {
    CHECK_EQ_U64(test, full_list_wait_survives_a_start(&raiser), 0);
}

static void t_the_book_differs_from_any_other_rejection_only_by_the_wait(ctest_t *test) {
    CHECK_EQ_U64(test, full_list_changes_only_the_wait(&raiser), 0);
}

static void t_a_clock_set_back_ends_the_wait(ctest_t *test) {
    CHECK_EQ_U64(test, full_list_clock_set_back_ends_the_wait(&raiser), 0);
}

static void t_a_stray_reply_starts_no_wait(ctest_t *test) {
    CHECK_EQ_U64(test, full_list_stray_reply_starts_no_wait(&raiser), 0);
}

CTEST_SUITE("labourwatch_full", {"a_full_list_gets_at_most_one_attempt_an_hour", t_a_full_list_gets_at_most_one_attempt_an_hour},
            {"a_waiting_finding_is_raised_once_within_an_hour_of_room",
             t_a_waiting_finding_is_raised_once_within_an_hour_of_room},
            {"any_other_rejection_is_tried_again_at_once", t_any_other_rejection_is_tried_again_at_once},
            {"the_wait_survives_a_restart", t_the_wait_survives_a_restart},
            {"the_book_differs_from_any_other_rejection_only_by_the_wait",
             t_the_book_differs_from_any_other_rejection_only_by_the_wait},
            {"a_clock_set_back_ends_the_wait", t_a_clock_set_back_ends_the_wait},
            {"a_stray_reply_starts_no_wait", t_a_stray_reply_starts_no_wait})
