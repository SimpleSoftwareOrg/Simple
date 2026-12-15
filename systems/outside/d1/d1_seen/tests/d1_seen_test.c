#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/d1/d1_seen/src/d1_seen_glue.h"

static const int64_t full_us = (int64_t)D1_SEEN_FULL_EVERY_S * 1000000;

static d1_seen_rows loose;
static outside_venue_venue venue;
static const d1_seen_view view = {.rows = &loose, .venue = &venue};
static const ev_bytes none = {.bytes = NULL, .len = 0, .reserved = 0};

static void ident_of(uint32_t number, uint8_t ident[D1_ID_BYTES]) {
    memset(ident, 0, D1_ID_BYTES);
    ident[D1_ID_BYTES - 2] = (uint8_t)(number >> 8);
    ident[D1_ID_BYTES - 1] = (uint8_t)number;
}

static calendar_put_event event_of(uint32_t number) {
    calendar_put_event put;
    memset(&put, 0, sizeof put);
    ident_of(number, put.event_id);
    put.start_utc = 1800000000;
    put.end_utc = 1800003600;
    return put;
}

static void venue_holds(uint32_t first, uint32_t last) {
    memset(&venue, 0, sizeof venue);
    for (uint32_t number = first; number <= last && number - first < OUTSIDE_VENUE_EVENTS_CAP; number++) {
        calendar_put_event put = event_of(number);
        venue.calendar.events[number - first].used = 1;
        memcpy(&venue.calendar.events[number - first].core, &put, sizeof put);
    }
}

static void put_texts(const ev_head *head, const calendar_put_event *put) {
    calendar_put_name name;
    calendar_put_event_series series;
    memset(&name, 0, sizeof name);
    memset(&series, 0, sizeof series);
    memcpy(name.event_id, put->event_id, D1_ID_BYTES);
    memcpy(series.event_id, put->event_id, D1_ID_BYTES);
    d1_seen_rows_on_put_name(&loose, head, &name, none);
    d1_seen_rows_on_put_slug(&loose, head, &name, none);
    d1_seen_rows_on_put_event_series(&loose, head, &series);
}

static void events(uint32_t first, uint32_t last) {
    ev_head head = {.time_us = 1};
    for (uint32_t number = first; number <= last; number++) {
        calendar_put_event put = event_of(number);
        d1_seen_rows_on_put_event(&loose, &head, &put);
        put_texts(&head, &put);
    }
}

static uint64_t digest_of(uint32_t number) {
    uint8_t ident[D1_ID_BYTES];
    ident_of(number, ident);
    return d1_seen_find(&loose, D1_SEEN_EVENT, ident)->digest;
}

static bool holds(uint8_t family, uint32_t number) {
    uint8_t ident[D1_ID_BYTES];
    ident_of(number, ident);
    return d1_seen_find(&loose, family, ident) != NULL;
}

static calendar_drop_event_gap gap_of(uint32_t after, uint32_t before, uint8_t bounds) {
    calendar_drop_event_gap gap;
    memset(&gap, 0, sizeof gap);
    ident_of(after, gap.after);
    ident_of(before, gap.before);
    gap.bounds = bounds;
    return gap;
}

static outcall_go go_of(uint16_t operation, uint16_t page) {
    outcall_go sent;
    d1_arg_page arg;
    memset(&sent, 0, sizeof sent);
    memset(&arg, 0, sizeof arg);
    arg.page = page;
    sent.operation = operation;
    memcpy(sent.arg, &arg, sizeof arg);
    return sent;
}

static void t_an_event_row_digests_its_four_puts_in_order(ctest_t *test) {
    ev_head head = {.time_us = 1};
    calendar_put_event put = event_of(5);
    calendar_put_name name;
    calendar_put_event_series series;
    ev_bytes text = {.bytes = (const unsigned char *)"Jazz", .len = 4, .reserved = 0};
    uint64_t expected = d1_seen_mix(d1_seen_start, &put, sizeof put);
    memset(&loose, 0, sizeof loose);
    memset(&name, 0, sizeof name);
    memset(&series, 0, sizeof series);
    memcpy(name.event_id, put.event_id, D1_ID_BYTES);
    memcpy(series.event_id, put.event_id, D1_ID_BYTES);
    name.text_bytes = 4;
    d1_seen_rows_on_put_event(&loose, &head, &put);
    d1_seen_rows_on_put_name(&loose, &head, &name, text);
    d1_seen_rows_on_put_slug(&loose, &head, &name, none);
    d1_seen_rows_on_put_event_series(&loose, &head, &series);
    expected = d1_seen_mix(d1_seen_mix(expected, &name, sizeof name), text.bytes, text.len);
    expected = d1_seen_mix(d1_seen_mix(expected, &name, sizeof name), NULL, 0);
    expected = d1_seen_mix(expected, &series, sizeof series);
    CHECK_EQ_U64(test, d1_seen_find(&loose, D1_SEEN_EVENT, put.event_id)->digest, expected);
    d1_seen_rows_on_put_event(&loose, &head, &put);
    CHECK_EQ_U64(test, d1_seen_find(&loose, D1_SEEN_EVENT, put.event_id)->digest, d1_seen_mix(d1_seen_start, &put, sizeof put));
    CHECK_EQ_U64(test, loose.count, 1);
}

static void t_a_gap_drops_at_most_eight_rows_inside_like_venue(ctest_t *test) {
    ev_head head = {.time_us = 1};
    calendar_drop_event_gap gap = gap_of(1, 12, 0);
    memset(&loose, 0, sizeof loose);
    events(1, 12);
    d1_seen_rows_on_drop_event_gap(&loose, &head, &gap);
    CHECK_EQ_U64(test, loose.count, 4);
    CHECK(test, holds(D1_SEEN_EVENT, 1));
    CHECK(test, !holds(D1_SEEN_EVENT, 9));
    CHECK(test, holds(D1_SEEN_EVENT, 10));
    CHECK(test, holds(D1_SEEN_EVENT, 12));
    d1_seen_rows_on_drop_series_gap(&loose, &head, &gap);
    CHECK_EQ_U64(test, loose.count, 4);
    d1_seen_rows_on_drop_event_gap(&loose, &head, &gap);
    CHECK_EQ_U64(test, loose.count, 2);
}

static void t_gap_bounds_reach_the_lowest_and_the_highest(ctest_t *test) {
    ev_head head = {.time_us = 1};
    calendar_drop_event_gap low = gap_of(0, 3, CALENDAR_GAP_FROM_LOWEST);
    calendar_drop_event_gap high = gap_of(4, 0, CALENDAR_GAP_TO_HIGHEST);
    memset(&loose, 0, sizeof loose);
    events(1, 6);
    d1_seen_rows_on_drop_event_gap(&loose, &head, &low);
    CHECK(test, !holds(D1_SEEN_EVENT, 2));
    CHECK(test, holds(D1_SEEN_EVENT, 3));
    d1_seen_rows_on_drop_event_gap(&loose, &head, &high);
    CHECK(test, holds(D1_SEEN_EVENT, 4));
    CHECK(test, !holds(D1_SEEN_EVENT, 5));
    CHECK_EQ_U64(test, loose.count, 2);
}

static void t_a_row_is_the_same_only_with_its_digest_and_an_empty_gap(ctest_t *test) {
    calendar_put_event put = event_of(5);
    uint8_t after[D1_ID_BYTES];
    d1_seen_span span = {D1_SEEN_EVENT, after, put.event_id};
    uint64_t digest;
    memset(&loose, 0, sizeof loose);
    events(3, 5);
    digest = digest_of(5);
    venue_holds(3, 5);
    ident_of(4, after);
    CHECK(test, d1_seen_same(&view, &span, digest));
    CHECK(test, !d1_seen_same(&view, &span, digest + 1u));
    ident_of(3, after);
    CHECK(test, !d1_seen_same(&view, &span, digest));
    CHECK_EQ_U64(test, d1_seen_copies(&view, &span), 1);
    ident_of(4, after);
    loose.full[D1_SEEN_EVENT] = 1;
    CHECK(test, !d1_seen_same(&view, &span, digest));
    loose.full[D1_SEEN_EVENT] = 0;
    loose.overflow = 1;
    CHECK(test, !d1_seen_same(&view, &span, digest));
}

static void t_a_row_is_the_same_only_while_venue_holds_it_and_no_gap(ctest_t *test) {
    calendar_put_event put = event_of(5);
    uint8_t after[D1_ID_BYTES];
    d1_seen_span span = {D1_SEEN_EVENT, after, put.event_id};
    uint64_t digest;
    memset(&loose, 0, sizeof loose);
    events(3, 5);
    digest = digest_of(5);
    venue_holds(3, 5);
    ident_of(4, after);
    CHECK(test, d1_seen_same(&view, &span, digest));
    venue.calendar.events[2].used = 0;
    CHECK(test, !d1_seen_same(&view, &span, digest));
    venue_holds(3, 5);
    venue.calendar.events[2].core.start_utc++;
    CHECK(test, !d1_seen_same(&view, &span, digest));
    venue_holds(3, 5);
    venue.calendar.events[2].name[0] = 'x';
    CHECK(test, !d1_seen_same(&view, &span, digest));
    venue_holds(3, 5);
    ident_of(3, after);
    CHECK(test, !d1_seen_same(&view, &span, digest));
}

static void t_the_stream_of_changes_from_a_cursor_is_never_tracked(ctest_t *test) {
    ev_head head = {.time_us = 1, .seq = 7};
    outcall_go changed = go_of(D1_OP_RESV_CHANGED, 0);
    d1_arg_changed arg = {.from_ms = 1};
    memcpy(changed.arg, &arg, sizeof arg);
    memset(&loose, 0, sizeof loose);
    CHECK_EQ_U64(test, d1_seen_family_of(D1_OP_RESV_ALL), D1_SEEN_BOOKING);
    CHECK_EQ_U64(test, d1_seen_family_of(D1_OP_RESV_CHANGED), D1_SEEN_NONE);
    CHECK_EQ_U64(test, d1_seen_family_of(D1_OP_CHECK), D1_SEEN_NONE);
    d1_seen_rows_on_go(&loose, &head, &changed);
    for (uint32_t family = 0; family < D1_SEEN_FAMILIES; family++) CHECK_EQ_U64(test, loose.full[family] + loose.page_go[family], 0);
}

static void walk_page(uint16_t operation, int64_t from_ms, uint16_t page, int64_t time_us) {
    ev_head head = {.time_us = time_us, .seq = 7};
    outcall_go sent = {.operation = operation};
    d1_arg_changed arg = {.from_ms = from_ms, .page = page};
    d1_done_changed done = {.rows = 1};
    outcall_result result = {.go_seq = 7, .outcome = OUTCALL_OUTCOME_OK};
    if (operation == D1_OP_RESV_CHANGED) memcpy(sent.arg, &arg, sizeof arg);
    memcpy(result.done_arg, &done, sizeof done);
    d1_seen_rows_on_go(&loose, &head, &sent);
    d1_seen_rows_on_result(&loose, &head, &result);
}

static void t_a_read_of_the_whole_table_is_a_listing_of_reservations(ctest_t *test) {
    sync_run_wanted wanted = {.adapter = SYNC_ADAPTER_D1};
    ev_head head = {.time_us = 1};
    memset(&loose, 0, sizeof loose);
    loose.readers = D1_SEEN_READERS;
    walk_page(D1_OP_RESV_CHANGED, 0, 0, 5);
    CHECK_EQ_U64(test, loose.whole_table, 1);
    CHECK_EQ_I64(test, loose.full_at_us[D1_SEEN_BOOKING], 5);
    CHECK_EQ_U64(test, loose.readers, D1_SEEN_READERS);
    walk_page(D1_OP_RESV_CHANGED, 9, 1, 6);
    CHECK_EQ_U64(test, loose.whole_table, 1);
    CHECK_EQ_I64(test, loose.full_at_us[D1_SEEN_BOOKING], 6);
    walk_page(D1_OP_RESV_CHANGED, 9, 0, 7);
    CHECK_EQ_U64(test, loose.whole_table, 0);
    CHECK_EQ_I64(test, loose.full_at_us[D1_SEEN_BOOKING], 6);
    walk_page(D1_OP_RESV_CHANGED, 0, 0, 8);
    CHECK_EQ_U64(test, loose.full[D1_SEEN_BOOKING], 0);
    d1_seen_rows_on_run_wanted(&loose, &head, &wanted);
    CHECK_EQ_U64(test, loose.whole_table, 0);
    CHECK_EQ_I64(test, loose.full_at_us[D1_SEEN_BOOKING], 0);
}

static void t_copies_cover_what_venue_holds_inside_8_at_a_time_8_most(ctest_t *test) {
    uint8_t after[D1_ID_BYTES];
    uint8_t before[D1_ID_BYTES];
    d1_seen_span span = {D1_SEEN_EVENT, after, before};
    memset(&loose, 0, sizeof loose);
    events(1, 20);
    venue_holds(1, 20);
    ident_of(1, after);
    ident_of(20, before);
    CHECK_EQ_U64(test, d1_seen_inside(&loose, &span), 18);
    CHECK_EQ_U64(test, d1_seen_held_inside(&venue, &span), 18);
    CHECK_EQ_U64(test, d1_seen_copies(&view, &span), 3);
    span.before = NULL;
    CHECK_EQ_U64(test, d1_seen_held_inside(&venue, &span), 19);
    span.after = NULL;
    CHECK_EQ_U64(test, d1_seen_inside(&loose, &span), 20);
    span.family = D1_SEEN_SERIES;
    CHECK_EQ_U64(test, d1_seen_copies(&view, &span), 1);
    span = (d1_seen_span){D1_SEEN_EVENT, after, before};
    venue_holds(1, 300);
    ident_of(300, before);
    CHECK_EQ_U64(test, d1_seen_copies(&view, &span), D1_SEEN_COPIES_MAX);
}

static void sweep_ends(int64_t time_us) {
    ev_head head = {.time_us = time_us};
    calendar_drop_event_gap gap = gap_of(0, 0, CALENDAR_GAP_FROM_LOWEST | CALENDAR_GAP_TO_HIGHEST);
    d1_seen_rows_on_drop_event_gap(&loose, &head, &gap);
}

static void t_a_failed_page_of_a_full_listing_makes_the_next_one_full(ctest_t *test) {
    ev_head head = {.time_us = full_us + 1, .seq = 40};
    outcall_go events_go = go_of(D1_OP_EVENTS, 0);
    outcall_go next_page = go_of(D1_OP_EVENTS, 1);
    outcall_result result;
    memset(&loose, 0, sizeof loose);
    memset(&result, 0, sizeof result);
    loose.full_at_us[D1_SEEN_EVENT] = 1;
    d1_seen_rows_on_go(&loose, &head, &events_go);
    result.go_seq = 40;
    d1_seen_rows_on_result(&loose, &head, &result);
    head.seq = 41;
    d1_seen_rows_on_go(&loose, &head, &next_page);
    CHECK_EQ_U64(test, loose.page_go[D1_SEEN_EVENT], 41);
    result.go_seq = 41;
    result.outcome = OUTCALL_OUTCOME_TIMEOUT;
    d1_seen_rows_on_result(&loose, &head, &result);
    CHECK_EQ_U64(test, loose.full_at_us[D1_SEEN_EVENT], 0);
    head.seq = 42;
    head.time_us += 600000000;
    d1_seen_rows_on_go(&loose, &head, &events_go);
    CHECK_EQ_U64(test, loose.full[D1_SEEN_EVENT], 1);
}

static void t_a_full_listing_counts_from_its_sweep_end(ctest_t *test) {
    ev_head head = {.time_us = full_us};
    outcall_go events_go = go_of(D1_OP_EVENTS, 0);
    calendar_drop_event_gap inside = gap_of(1, 3, 0);
    memset(&loose, 0, sizeof loose);
    d1_seen_rows_on_go(&loose, &head, &events_go);
    d1_seen_rows_on_drop_event_gap(&loose, &head, &inside);
    CHECK_EQ_U64(test, loose.full_at_us[D1_SEEN_EVENT], 0);
    sweep_ends(full_us + 5);
    CHECK_EQ_U64(test, loose.full_at_us[D1_SEEN_EVENT], full_us + 5);
    head.time_us += 10;
    d1_seen_rows_on_go(&loose, &head, &events_go);
    CHECK_EQ_U64(test, loose.full[D1_SEEN_EVENT], 0);
    sweep_ends(full_us + 20);
    CHECK_EQ_U64(test, loose.full_at_us[D1_SEEN_EVENT], full_us + 5);
}

static void t_a_start_between_pages_of_a_full_listing_keeps_it_full(ctest_t *test) {
    ev_head head = {.time_us = full_us};
    outcall_go events_go = go_of(D1_OP_EVENTS, 0);
    ev_started started;
    memset(&loose, 0, sizeof loose);
    memset(&started, 0, sizeof started);
    d1_seen_rows_on_go(&loose, &head, &events_go);
    sweep_ends(full_us);
    head.time_us += full_us;
    d1_seen_rows_on_go(&loose, &head, &events_go);
    CHECK_EQ_U64(test, loose.full[D1_SEEN_EVENT], 1);
    d1_seen_rows_on_rt_started(&loose, &head, &started);
    head.time_us += 1;
    d1_seen_rows_on_go(&loose, &head, &events_go);
    CHECK_EQ_U64(test, loose.full[D1_SEEN_EVENT], 1);
    sweep_ends(head.time_us);
    head.time_us += 1;
    d1_seen_rows_on_go(&loose, &head, &events_go);
    CHECK_EQ_U64(test, loose.full[D1_SEEN_EVENT], 0);
}

static void t_a_clock_that_went_back_or_is_unknown_makes_listings_full(ctest_t *test) {
    ev_head head = {.time_us = full_us};
    outcall_go events_go = go_of(D1_OP_EVENTS, 0);
    memset(&loose, 0, sizeof loose);
    d1_seen_rows_on_go(&loose, &head, &events_go);
    head.time_us = full_us - 1;
    d1_seen_rows_on_go(&loose, &head, &events_go);
    CHECK_EQ_U64(test, loose.full[D1_SEEN_EVENT], 1);
    head.time_us = INT64_MIN;
    d1_seen_rows_on_go(&loose, &head, &events_go);
    CHECK_EQ_U64(test, loose.full[D1_SEEN_EVENT], 1);
    head.time_us = INT64_MAX;
    d1_seen_rows_on_go(&loose, &head, &events_go);
    CHECK_EQ_U64(test, loose.full[D1_SEEN_EVENT], 1);
}


static void t_each_listing_is_full_first_and_again_six_hours_later(ctest_t *test) {
    ev_head head = {.time_us = full_us};
    outcall_go events_go = go_of(D1_OP_EVENTS, 0);
    outcall_go series_go = go_of(D1_OP_SERIES, 0);
    outcall_go later = go_of(D1_OP_EVENTS, 1);
    memset(&loose, 0, sizeof loose);
    d1_seen_rows_on_go(&loose, &head, &events_go);
    CHECK_EQ_U64(test, loose.full[D1_SEEN_EVENT], 1);
    sweep_ends(head.time_us);
    head.time_us += full_us - 1;
    d1_seen_rows_on_go(&loose, &head, &events_go);
    CHECK_EQ_U64(test, loose.full[D1_SEEN_EVENT], 0);
    d1_seen_rows_on_go(&loose, &head, &series_go);
    CHECK_EQ_U64(test, loose.full[D1_SEEN_SERIES], 1);
    head.time_us += 1;
    d1_seen_rows_on_go(&loose, &head, &later);
    CHECK_EQ_U64(test, loose.full[D1_SEEN_EVENT], 0);
    d1_seen_rows_on_go(&loose, &head, &events_go);
    CHECK_EQ_U64(test, loose.full[D1_SEEN_EVENT], 1);
    loose.overflow = 1;
    head.time_us += 1;
    d1_seen_rows_on_go(&loose, &head, &events_go);
    CHECK_EQ_U64(test, loose.full[D1_SEEN_EVENT], 1);
}

static void t_a_full_table_overflows_and_a_pull_again_forgets_it(ctest_t *test) {
    ev_head head = {.time_us = 1};
    ev_started started = {.starts = 2};
    d1_pull_again again;
    memset(&again, 0, sizeof again);
    memset(&loose, 0, sizeof loose);
    events(1, D1_SEEN_CAP + 1u);
    CHECK_EQ_U64(test, loose.count, D1_SEEN_CAP);
    CHECK_EQ_U64(test, loose.overflow, 1);
    CHECK(test, !holds(D1_SEEN_EVENT, D1_SEEN_CAP + 1u));
    d1_seen_rows_on_rt_started(&loose, &head, &started);
    CHECK_EQ_U64(test, loose.count, D1_SEEN_CAP);
    CHECK_EQ_U64(test, loose.overflow, 1);
    d1_seen_rows_on_pull_again(&loose, &head, &again);
    CHECK_EQ_U64(test, loose.count, 0);
    CHECK_EQ_U64(test, loose.overflow, 0);
}

static void t_a_full_listing_clears_an_overflow(ctest_t *test) {
    ev_head head = {.time_us = 1};
    outcall_go events_go = go_of(D1_OP_EVENTS, 0);
    memset(&loose, 0, sizeof loose);
    events(1, D1_SEEN_CAP + 1u);
    loose.full_at_us[D1_SEEN_EVENT] = 1;
    CHECK_EQ_U64(test, loose.overflow, 1);
    d1_seen_rows_on_go(&loose, &head, &events_go);
    CHECK_EQ_U64(test, loose.full[D1_SEEN_EVENT], 1);
    CHECK_EQ_U64(test, loose.overflow, 0);
    d1_seen_rows_on_go(&loose, &head, &events_go);
    CHECK_EQ_U64(test, loose.full[D1_SEEN_EVENT], 0);
}

static void t_any_change_to_one_byte_of_a_put_changes_its_digest(ctest_t *test) {
    calendar_put_event put = event_of(7);
    unsigned char copy[sizeof put];
    uint64_t digest = d1_seen_mix(d1_seen_start, &put, sizeof put);
    bool every = true;
    for (size_t index = 0; index < sizeof put; index++) {
        for (unsigned flip = 1; flip <= UINT8_MAX; flip++) {
            memcpy(copy, &put, sizeof put);
            copy[index] = (unsigned char)(copy[index] ^ flip);
            every = every && d1_seen_mix(d1_seen_start, copy, sizeof copy) != digest;
        }
    }
    CHECK(test, every);
}

CTEST_SUITE("d1_seen",
            {"an_event_row_digests_its_four_puts_in_order", t_an_event_row_digests_its_four_puts_in_order},
            {"a_gap_drops_at_most_eight_rows_inside_like_venue", t_a_gap_drops_at_most_eight_rows_inside_like_venue},
            {"gap_bounds_reach_the_lowest_and_the_highest", t_gap_bounds_reach_the_lowest_and_the_highest},
            {"a_row_is_the_same_only_with_its_digest_and_an_empty_gap", t_a_row_is_the_same_only_with_its_digest_and_an_empty_gap},
            {"a_row_is_the_same_only_while_venue_holds_it_and_no_gap",
             t_a_row_is_the_same_only_while_venue_holds_it_and_no_gap},
            {"the_stream_of_changes_from_a_cursor_is_never_tracked",
             t_the_stream_of_changes_from_a_cursor_is_never_tracked},
            {"a_read_of_the_whole_table_is_a_listing_of_reservations",
             t_a_read_of_the_whole_table_is_a_listing_of_reservations},
            {"copies_cover_what_venue_holds_inside_8_at_a_time_8_most",
             t_copies_cover_what_venue_holds_inside_8_at_a_time_8_most},
            {"a_failed_page_of_a_full_listing_makes_the_next_one_full",
             t_a_failed_page_of_a_full_listing_makes_the_next_one_full},
            {"a_full_listing_counts_from_its_sweep_end", t_a_full_listing_counts_from_its_sweep_end},
            {"a_start_between_pages_of_a_full_listing_keeps_it_full",
             t_a_start_between_pages_of_a_full_listing_keeps_it_full},
            {"a_clock_that_went_back_or_is_unknown_makes_listings_full",
             t_a_clock_that_went_back_or_is_unknown_makes_listings_full},
            {"each_listing_is_full_first_and_again_six_hours_later", t_each_listing_is_full_first_and_again_six_hours_later},
            {"a_full_table_overflows_and_a_pull_again_forgets_it",
             t_a_full_table_overflows_and_a_pull_again_forgets_it},
            {"a_full_listing_clears_an_overflow", t_a_full_listing_clears_an_overflow},
            {"any_change_to_one_byte_of_a_put_changes_its_digest", t_any_change_to_one_byte_of_a_put_changes_its_digest})
