#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/d1/d1_parse/tests/d1_parse_bench.h"

enum { LIST_MAX = 24, PAGE_ROWS = D1_PARSE_EVENTS_PAGE, HOUR_S = 3600 };

static const char prefix[] = "e1e1e1e1-2222-4333-8444-00000000";

typedef struct listing {
    uint32_t numbers[LIST_MAX];
    uint32_t count;
    uint32_t changed;
} listing;

static fx_row rows[PAGE_ROWS];

static listing run_of(uint32_t first, uint32_t last) {
    listing list;
    memset(&list, 0, sizeof list);
    for (uint32_t number = first; number <= last && list.count < LIST_MAX; number++) list.numbers[list.count++] = number;
    return list;
}

static listing without(listing list, uint32_t first, uint32_t last) {
    listing kept = list;
    kept.count = 0;
    for (uint32_t index = 0; index < list.count; index++) {
        if (list.numbers[index] < first || list.numbers[index] > last) kept.numbers[kept.count++] = list.numbers[index];
    }
    return kept;
}

static core_str_t answer_of(uint16_t operation, const listing *list) {
    for (uint32_t index = 0; index < list->count; index++) {
        const char *ident = fx_quoted(fx_numbered_id(prefix, list->numbers[index]));
        if (operation == D1_OP_EVENTS) rows[index] = fx_event_row(ident);
        if (operation == D1_OP_SERIES) rows[index] = fx_series_row(ident, "\"Серия\"");
        if (operation == D1_OP_RESV_ALL) rows[index] = fx_resv_row(ident);
        if (list->numbers[index] == list->changed) rows[index].value[FX_COL_NAME] = "\"Друго име\"";
    }
    return fx_answer(rows, list->count);
}

static d1_arg_page first_page(void) {
    d1_arg_page arg;
    memset(&arg, 0, sizeof arg);
    arg.flags = D1_PAGE_GAPS_OK;
    return arg;
}

static uint8_t pull(uint16_t operation, const listing *list) {
    d1_arg_page arg = first_page();
    uint8_t done[D1_DONE_BYTES];
    return bench_call_done(operation, &arg, answer_of(operation, list), done);
}

static core_str_t full_page(void) {
    for (uint32_t number = 1; number <= PAGE_ROWS; number++) {
        rows[number - 1u] = fx_event_row(fx_quoted(fx_numbered_id(prefix, number)));
    }
    return fx_answer(rows, PAGE_ROWS);
}

static uint8_t pull_page(core_str_t answer, d1_arg_page *arg) {
    d1_done_page done;
    uint8_t outcome = bench_call_done(D1_OP_EVENTS, arg, answer, &done);
    memcpy(arg->after_row, done.last_row, D1_ID_BYTES);
    memcpy(arg->after_issued, done.last_issued, D1_ID_BYTES);
    arg->page++;
    arg->flags = done.flags;
    return outcome;
}

static bool venue_fact(uint16_t kind, uint32_t number) {
    static unsigned char fact[sizeof(reservations_core)];
    uint32_t bytes = kind == OUTSIDE_FOREIGN_RESERVATIONS_SET ? sizeof(reservations_core)
                     : kind == OUTSIDE_FOREIGN_CALENDAR_SERIES_SET ? sizeof(calendar_put_series)
                     : kind == OUTSIDE_FOREIGN_CALENDAR_EVENT_SET ? sizeof(calendar_event_set)
                                                                  : sizeof(calendar_drop_event);
    memset(fact, 0, sizeof fact);
    fx_id(fx_numbered_id(prefix, number), fact);
    return d1_parse_bench_fold(kind, fact, bytes, true) == EVTEST_OK;
}

static uint16_t held_kind(uint16_t operation) {
    if (operation == D1_OP_SERIES) return OUTSIDE_FOREIGN_CALENDAR_SERIES_SET;
    return operation == D1_OP_RESV_ALL ? OUTSIDE_FOREIGN_RESERVATIONS_SET : OUTSIDE_FOREIGN_CALENDAR_EVENT_SET;
}

static bool venue_holds(uint16_t operation, uint32_t first, uint32_t last) {
    bool held = true;
    for (uint32_t number = first; number <= last; number++) held = held && venue_fact(held_kind(operation), number);
    return held;
}

static bool venue_drops(uint32_t first, uint32_t last) {
    bool dropped = true;
    for (uint32_t number = first; number <= last; number++) {
        dropped = dropped && venue_fact(OUTSIDE_FOREIGN_CALENDAR_EVENT_REMOVED, number);
    }
    return dropped;
}

static bool venue_takes(uint16_t operation, const listing *list) {
    bool held = true;
    for (uint32_t index = 0; index < list->count; index++) {
        held = held && venue_holds(operation, list->numbers[index], list->numbers[index]);
    }
    return held;
}

static bool settled(uint16_t operation, const listing *list) {
    bool opened = d1_parse_bench_open() && pull(operation, list) == OUTCALL_OUTCOME_OK && venue_takes(operation, list);
    d1_parse_bench_later(HOUR_S / 6);
    return opened && bench_count(OUTSIDE_FOREIGN_CALENDAR_PUT_EVENT) + bench_count(OUTSIDE_FOREIGN_CALENDAR_PUT_SERIES) +
                         bench_count(OUTSIDE_FOREIGN_RESERVATIONS_PUT) == list->count;
}

static uint32_t event_puts(void) {
    return bench_count(OUTSIDE_FOREIGN_CALENDAR_PUT_EVENT) + bench_count(OUTSIDE_FOREIGN_CALENDAR_PUT_NAME) +
           bench_count(OUTSIDE_FOREIGN_CALENDAR_PUT_SLUG) + bench_count(OUTSIDE_FOREIGN_CALENDAR_PUT_EVENT_SERIES);
}

static uint32_t gaps(void) {
    return bench_count(OUTSIDE_FOREIGN_CALENDAR_DROP_EVENT_GAP);
}

static void t_a_second_events_pull_within_the_hour_puts_no_unchanged_row(ctest_t *test) {
    listing list = run_of(1, 5);
    outcall_result first;
    outcall_result result;
    CHECK(test, settled(D1_OP_EVENTS, &list));
    CHECK(test, bench_result(&first));
    CHECK_EQ_U64(test, pull(D1_OP_EVENTS, &list), OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, event_puts(), 0);
    CHECK_EQ_U64(test, gaps(), 1);
    CHECK(test, bench_result(&result));
    CHECK_EQ_U64(test, result.commands, first.commands);
    CHECK_EQ_MEM(test, result.done_arg, sizeof result.done_arg, first.done_arg, sizeof first.done_arg);
}

static void t_a_changed_event_is_put_again_alone(ctest_t *test) {
    listing list = run_of(1, 5);
    CHECK(test, settled(D1_OP_EVENTS, &list));
    list.changed = 3;
    CHECK_EQ_U64(test, pull(D1_OP_EVENTS, &list), OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, event_puts(), 4);
    CHECK_EQ_U64(test, gaps(), 2);
}

static void t_an_event_deleted_mid_list_puts_the_next_row_with_its_gap(ctest_t *test) {
    listing list = run_of(1, 5);
    listing shorter = without(list, 3, 3);
    CHECK(test, settled(D1_OP_EVENTS, &list));
    CHECK_EQ_U64(test, pull(D1_OP_EVENTS, &shorter), OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, bench_count(OUTSIDE_FOREIGN_CALENDAR_PUT_EVENT), 1);
    CHECK_EQ_U64(test, gaps(), 2);
    CHECK_EQ_U64(test, d1_parse_bench_seen()->count, 4);
    CHECK_EQ_U64(test, pull(D1_OP_EVENTS, &shorter), OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, bench_count(OUTSIDE_FOREIGN_CALENDAR_PUT_EVENT), 1);
    CHECK(test, venue_drops(3, 3));
    CHECK_EQ_U64(test, pull(D1_OP_EVENTS, &shorter), OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, event_puts(), 0);
}

static void t_a_gap_wider_than_eight_clears_in_one_pull_after_quiet_rows(ctest_t *test) {
    listing list = run_of(1, 20);
    listing shorter = without(list, 11, 19);
    CHECK(test, settled(D1_OP_EVENTS, &list));
    CHECK_EQ_U64(test, pull(D1_OP_EVENTS, &shorter), OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, bench_count(OUTSIDE_FOREIGN_CALENDAR_PUT_EVENT), 1);
    CHECK_EQ_U64(test, gaps(), 3);
    CHECK_EQ_U64(test, d1_parse_bench_seen()->count, 11);
    CHECK(test, venue_drops(11, 19));
    CHECK_EQ_U64(test, pull(D1_OP_EVENTS, &shorter), OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, event_puts(), 0);
    CHECK_EQ_U64(test, gaps(), 1);
}

static void t_the_tail_leaves_through_the_sweep_end_gap(ctest_t *test) {
    listing list = run_of(1, 12);
    listing head = run_of(1, 2);
    CHECK(test, settled(D1_OP_EVENTS, &list));
    CHECK_EQ_U64(test, pull(D1_OP_EVENTS, &head), OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, event_puts(), 0);
    CHECK_EQ_U64(test, gaps(), 2);
    CHECK_EQ_U64(test, d1_parse_bench_seen()->count, 2);
    CHECK(test, venue_drops(3, 12));
    CHECK_EQ_U64(test, pull(D1_OP_EVENTS, &head), OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, event_puts(), 0);
    CHECK_EQ_U64(test, gaps(), 1);
}

static void t_a_restart_keeps_seen_and_puts_no_unchanged_row(ctest_t *test) {
    listing list = run_of(1, 5);
    CHECK(test, settled(D1_OP_EVENTS, &list));
    CHECK(test, d1_parse_bench_restart());
    CHECK_EQ_U64(test, d1_parse_bench_seen()->count, 5);
    CHECK_EQ_U64(test, pull(D1_OP_EVENTS, &list), OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, event_puts(), 0);
}

static void t_a_restart_still_puts_every_row_within_the_hour(ctest_t *test) {
    listing list = run_of(1, 5);
    CHECK(test, settled(D1_OP_EVENTS, &list));
    CHECK(test, d1_parse_bench_restart());
    d1_parse_bench_later(HOUR_S - HOUR_S / 6 - 1);
    CHECK_EQ_U64(test, pull(D1_OP_EVENTS, &list), OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, event_puts(), 0);
    d1_parse_bench_later(1);
    CHECK_EQ_U64(test, pull(D1_OP_EVENTS, &list), OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, event_puts(), 5 * 4);
}

static bool two_pages_settled(void) {
    d1_arg_page arg = first_page();
    bool done = d1_parse_bench_open() && pull_page(full_page(), &arg) == OUTCALL_OUTCOME_OK;
    done = done && venue_holds(D1_OP_EVENTS, 1, PAGE_ROWS) && pull_page(fx_answer(rows, 0), &arg) == OUTCALL_OUTCOME_OK;
    done = done && gaps() == 1;
    d1_parse_bench_later(HOUR_S / 6);
    return done;
}

static void t_a_start_between_pages_still_finishes_a_full_listing(ctest_t *test) {
    d1_arg_page arg = first_page();
    CHECK(test, two_pages_settled());
    d1_parse_bench_later(HOUR_S);
    CHECK_EQ_U64(test, pull_page(full_page(), &arg), OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, event_puts(), PAGE_ROWS * 4);
    CHECK(test, d1_parse_bench_restart());
    arg = first_page();
    CHECK_EQ_U64(test, pull_page(full_page(), &arg), OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, event_puts(), PAGE_ROWS * 4);
    CHECK_EQ_U64(test, pull_page(fx_answer(rows, 0), &arg), OUTCALL_OUTCOME_OK);
    arg = first_page();
    CHECK_EQ_U64(test, pull_page(full_page(), &arg), OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, event_puts(), 0);
}

static void t_a_pull_again_puts_every_row(ctest_t *test) {
    listing list = run_of(1, 5);
    d1_pull_again again;
    CHECK(test, settled(D1_OP_EVENTS, &list));
    memset(&again, 0, sizeof again);
    again.operation = D1_OP_EVENTS;
    CHECK_EQ_U64(test, d1_parse_bench_fold(D1_PULL_AGAIN, &again, sizeof again, true), EVTEST_OK);
    CHECK_EQ_U64(test, pull(D1_OP_EVENTS, &list), OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, event_puts(), 5 * 4);
}

static void t_the_first_pull_an_hour_later_puts_every_row_venue_refused(ctest_t *test) {
    listing list = run_of(1, 5);
    CHECK(test, settled(D1_OP_EVENTS, &list));
    d1_parse_bench_later(HOUR_S - HOUR_S / 6 - 1);
    CHECK_EQ_U64(test, pull(D1_OP_EVENTS, &list), OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, event_puts(), 0);
    d1_parse_bench_later(1);
    CHECK_EQ_U64(test, pull(D1_OP_EVENTS, &list), OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, event_puts(), 5 * 4);
    CHECK_EQ_U64(test, gaps(), 6);
}

static void t_series_skip_unchanged_rows_too(ctest_t *test) {
    listing list = run_of(1, 4);
    CHECK(test, settled(D1_OP_SERIES, &list));
    CHECK_EQ_U64(test, pull(D1_OP_SERIES, &list), OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, bench_count(OUTSIDE_FOREIGN_CALENDAR_PUT_SERIES), 0);
    CHECK_EQ_U64(test, bench_count(OUTSIDE_FOREIGN_CALENDAR_DROP_SERIES_GAP), 1);
}

static void t_a_refused_reservation_text_is_put_again_at_the_next_listing(ctest_t *test) {
    listing list = run_of(1, 4);
    CHECK(test, settled(D1_OP_RESV_ALL, &list));
    CHECK_EQ_U64(test, pull(D1_OP_RESV_ALL, &list), OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, bench_count(OUTSIDE_FOREIGN_RESERVATIONS_PUT), 4);
    d1_parse_bench_later(HOUR_S);
    CHECK_EQ_U64(test, pull(D1_OP_RESV_ALL, &list), OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, bench_count(OUTSIDE_FOREIGN_RESERVATIONS_PUT), 4);
    CHECK_EQ_U64(test, d1_parse_bench_seen()->count, 0);
}

static void t_a_new_event_venue_refused_is_put_again_at_the_next_pull(ctest_t *test) {
    listing list = run_of(1, 4);
    CHECK(test, d1_parse_bench_open());
    CHECK_EQ_U64(test, pull(D1_OP_EVENTS, &list), OUTCALL_OUTCOME_OK);
    CHECK(test, venue_holds(D1_OP_EVENTS, 1, 2) && venue_holds(D1_OP_EVENTS, 4, 4));
    d1_parse_bench_later(HOUR_S / 6);
    CHECK_EQ_U64(test, pull(D1_OP_EVENTS, &list), OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, event_puts(), 4);
    CHECK(test, venue_holds(D1_OP_EVENTS, 3, 3));
    CHECK_EQ_U64(test, pull(D1_OP_EVENTS, &list), OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, event_puts(), 0);
}

static void t_a_wide_venue_gap_after_a_pull_again_is_put_until_venue_drops_it(ctest_t *test) {
    static listing list;
    static listing ends;
    static d1_pull_again again = {.operation = D1_OP_EVENTS};
    list = run_of(1, 20);
    ends = run_of(1, 1);
    ends.numbers[ends.count++] = 20;
    CHECK(test, settled(D1_OP_EVENTS, &list));
    CHECK_EQ_U64(test, d1_parse_bench_fold(D1_PULL_AGAIN, &again, sizeof again, true), EVTEST_OK);
    CHECK_EQ_U64(test, pull(D1_OP_EVENTS, &ends), OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, bench_count(OUTSIDE_FOREIGN_CALENDAR_PUT_EVENT), 2);
    CHECK_EQ_U64(test, pull(D1_OP_EVENTS, &ends), OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, bench_count(OUTSIDE_FOREIGN_CALENDAR_PUT_EVENT), 1);
    CHECK_EQ_U64(test, gaps(), 3);
    CHECK(test, venue_drops(2, 19));
    CHECK_EQ_U64(test, pull(D1_OP_EVENTS, &ends), OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, event_puts(), 0);
}

static void t_a_gap_needing_many_copies_is_put_at_most_eight_times(ctest_t *test) {
    static listing list;
    list = run_of(1, 20);
    list.numbers[list.count++] = 200;
    CHECK(test, settled(D1_OP_EVENTS, &list));
    CHECK(test, venue_holds(D1_OP_EVENTS, 21, 199));
    CHECK_EQ_U64(test, pull(D1_OP_EVENTS, &list), OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, bench_count(OUTSIDE_FOREIGN_CALENDAR_PUT_EVENT), 1);
    CHECK_EQ_U64(test, gaps(), D1_SEEN_COPIES_MAX + 1u);
}

static void t_a_failed_page_of_a_full_pull_leaves_the_next_one_full(ctest_t *test) {
    listing list = run_of(1, 5);
    d1_arg_page arg;
    memset(&arg, 0, sizeof arg);
    arg.flags = D1_PAGE_GAPS_OK;
    CHECK(test, settled(D1_OP_EVENTS, &list));
    d1_parse_bench_later(HOUR_S);
    CHECK(test, d1_parse_bench_call(D1_OP_EVENTS, &arg, 500, fx_text("")) != OUTCALL_OUTCOME_OK);
    d1_parse_bench_later(HOUR_S / 6);
    CHECK_EQ_U64(test, pull(D1_OP_EVENTS, &list), OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, event_puts(), 5 * 4);
}

static void t_a_clock_that_went_back_puts_every_row(ctest_t *test) {
    listing list = run_of(1, 5);
    CHECK(test, settled(D1_OP_EVENTS, &list));
    d1_parse_bench_later(-HOUR_S);
    CHECK_EQ_U64(test, pull(D1_OP_EVENTS, &list), OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, event_puts(), 5 * 4);
}

static void t_an_overflowed_table_puts_every_row(ctest_t *test) {
    listing list = run_of(1, 5);
    calendar_put_event put;
    CHECK(test, settled(D1_OP_EVENTS, &list));
    memset(&put, 0, sizeof put);
    for (uint32_t number = 0; number <= D1_SEEN_CAP; number++) {
        put.event_id[0] = 0xF0;
        put.event_id[1] = (uint8_t)(number >> 8);
        put.event_id[2] = (uint8_t)number;
        CHECK_EQ_U64(test, d1_parse_bench_fold(OUTSIDE_FOREIGN_CALENDAR_PUT_EVENT, &put, sizeof put, true), EVTEST_OK);
    }
    CHECK_EQ_U64(test, d1_parse_bench_seen()->overflow, 1);
    CHECK_EQ_U64(test, pull(D1_OP_EVENTS, &list), OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, event_puts(), 5 * 4);
}

CTEST_SUITE("d1_parse_seen",
            {"a_second_events_pull_within_the_hour_puts_no_unchanged_row",
             t_a_second_events_pull_within_the_hour_puts_no_unchanged_row},
            {"a_changed_event_is_put_again_alone", t_a_changed_event_is_put_again_alone},
            {"an_event_deleted_mid_list_puts_the_next_row_with_its_gap",
             t_an_event_deleted_mid_list_puts_the_next_row_with_its_gap},
            {"a_gap_wider_than_eight_clears_in_one_pull_after_quiet_rows",
             t_a_gap_wider_than_eight_clears_in_one_pull_after_quiet_rows},
            {"the_tail_leaves_through_the_sweep_end_gap", t_the_tail_leaves_through_the_sweep_end_gap},
            {"a_restart_keeps_seen_and_puts_no_unchanged_row", t_a_restart_keeps_seen_and_puts_no_unchanged_row},
            {"a_restart_still_puts_every_row_within_the_hour", t_a_restart_still_puts_every_row_within_the_hour},
            {"a_pull_again_puts_every_row", t_a_pull_again_puts_every_row},
            {"the_first_pull_an_hour_later_puts_every_row_venue_refused",
             t_the_first_pull_an_hour_later_puts_every_row_venue_refused},
            {"series_skip_unchanged_rows_too", t_series_skip_unchanged_rows_too},
            {"a_refused_reservation_text_is_put_again_at_the_next_listing",
             t_a_refused_reservation_text_is_put_again_at_the_next_listing},
            {"a_new_event_venue_refused_is_put_again_at_the_next_pull",
             t_a_new_event_venue_refused_is_put_again_at_the_next_pull},
            {"a_wide_venue_gap_after_a_pull_again_is_put_until_venue_drops_it",
             t_a_wide_venue_gap_after_a_pull_again_is_put_until_venue_drops_it},
            {"a_gap_needing_many_copies_is_put_at_most_eight_times", t_a_gap_needing_many_copies_is_put_at_most_eight_times},
            {"a_start_between_pages_still_finishes_a_full_listing",
             t_a_start_between_pages_still_finishes_a_full_listing},
            {"a_failed_page_of_a_full_pull_leaves_the_next_one_full", t_a_failed_page_of_a_full_pull_leaves_the_next_one_full},
            {"a_clock_that_went_back_puts_every_row", t_a_clock_that_went_back_puts_every_row},
            {"an_overflowed_table_puts_every_row", t_an_overflowed_table_puts_every_row})
