#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/d1/d1_parse/tests/d1_parse_bench.h"

enum { LISTED = 3, ADDED = 4, DAY_S = 86400, STARTS = 50, FULL_A_DAY = 4, MINUTE_S = 60 };

static const char prefix[] = "c0c1c2c3-d0d1-4e0e-9f0f-00000000";
static const char key[] = "\"2027-01-14T09:07:00.250\"";
static const char other_notes[] = "\"Друга маса\"";
static fx_row rows[D1_SEEN_BOOKING_PAGE];
static unsigned char fact[sizeof(reservations_core) + RESERVATIONS_TEXTS_TAIL_MAX];

static uint32_t puts_made(void) { return d1_parse_bench_count(OUTSIDE_FOREIGN_RESERVATIONS_PUT); }

static void plain_rows(uint32_t count) {
    for (uint32_t index = 0; index < count; index++) {
        rows[index] = fx_changed_row(fx_quoted(fx_numbered_id(prefix, (size_t)index + 1u)), key);
    }
}

static uint32_t read_page(int64_t from_ms, uint16_t page, uint32_t count) {
    d1_arg_changed arg;
    memset(&arg, 0, sizeof arg);
    arg.from_ms = from_ms;
    arg.page = page;
    if (d1_parse_bench_call(D1_OP_RESV_CHANGED, &arg, BENCH_HTTP_OK, fx_answer(rows, count)) != OUTCALL_OUTCOME_OK) return UINT32_MAX;
    return puts_made();
}

static uint32_t start_and_read(int64_t seconds, uint32_t count) {
    d1_parse_bench_later(seconds);
    return d1_parse_bench_restart() ? read_page(0, 0, count) : UINT32_MAX;
}

static bool venue_says(uint32_t nth, bool notes_refused) {
    reservations_core core;
    uint32_t length = 0;
    const unsigned char *record = d1_parse_bench_record(OUTSIDE_FOREIGN_RESERVATIONS_PUT, nth, &length, NULL);
    if (record == NULL || length > sizeof fact) return false;
    memcpy(&core, record, sizeof core);
    memcpy(fact, record, length);
    if (notes_refused) length -= core.notes_bytes;
    if (notes_refused) core.notes_bytes = 0;
    memcpy(fact, &core, sizeof core);
    return d1_parse_bench_fold(OUTSIDE_FOREIGN_RESERVATIONS_SET, fact, length, true) == EVTEST_OK;
}

static bool settled(uint32_t count) {
    bool taken = d1_parse_bench_open();
    plain_rows(count);
    taken = taken && read_page(0, 0, count) == count;
    for (uint32_t nth = 0; nth < count; nth++) taken = taken && venue_says(nth, false);
    return taken;
}

static void t_a_start_puts_no_unchanged_reservation(ctest_t *test) {
    CHECK(test, settled(LISTED));
    CHECK_EQ_U64(test, start_and_read(1, LISTED), 0);
    CHECK_EQ_U64(test, start_and_read(MINUTE_S, LISTED), 0);
}

static void t_fifty_starts_a_day_put_every_row_four_times(ctest_t *test) {
    uint32_t whole = 0;
    CHECK(test, settled(LISTED));
    for (uint32_t start = 0; start < STARTS; start++) {
        uint32_t put = start_and_read(DAY_S / STARTS, LISTED);
        CHECK(test, put == 0 || put == LISTED);
        if (put == LISTED) whole++;
    }
    CHECK(test, whole == FULL_A_DAY || whole == FULL_A_DAY - 1);
}

static void t_what_changed_while_stopped_is_put(ctest_t *test) {
    CHECK(test, settled(LISTED));
    plain_rows(ADDED);
    rows[0].value[FX_COL_NOTES] = other_notes;
    rows[1].value[FX_COL_STATUS] = "\"cancelled\"";
    rows[1].value[FX_COL_CANCELLED] = "\"2027-01-14T10:00:00.000Z\"";
    CHECK_EQ_U64(test, start_and_read(1, ADDED), 3);
    CHECK_EQ_U64(test, d1_parse_bench_count(OUTSIDE_FOREIGN_RESERVATIONS_PUT_CANCELLED), 1);
    for (uint32_t nth = 0; nth < 3; nth++) CHECK(test, venue_says(nth, false));
    CHECK_EQ_U64(test, start_and_read(1, ADDED), 0);
}

static uint32_t drops_of_missing(size_t number) {
    d1_arg_missing arg;
    fx_row gone;
    memset(&arg, 0, sizeof arg);
    memset(&gone, 0, sizeof gone);
    arg.count = LISTED;
    arg.from_lowest = 1;
    fx_id(fx_numbered_id(prefix, LISTED), arg.upto);
    gone.value[FX_COL_ID] = fx_quoted(fx_numbered_id(prefix, number));
    if (d1_parse_bench_call(D1_OP_RESV_MISSING, &arg, BENCH_HTTP_OK, fx_answer(&gone, 1)) != OUTCALL_OUTCOME_OK) return UINT32_MAX;
    return d1_parse_bench_count(OUTSIDE_FOREIGN_RESERVATIONS_DROP);
}

static void t_what_was_deleted_while_stopped_is_dropped(ctest_t *test) {
    CHECK(test, settled(LISTED));
    rows[1] = rows[2];
    CHECK_EQ_U64(test, start_and_read(1, LISTED - 1), 0);
    CHECK_EQ_U64(test, drops_of_missing(2), 1);
    plain_rows(LISTED);
    CHECK_EQ_U64(test, start_and_read(1, LISTED), 1);
}

static void t_a_refused_text_is_put_at_every_start(ctest_t *test) {
    CHECK(test, settled(LISTED));
    rows[1].value[FX_COL_NOTES] = other_notes;
    CHECK_EQ_U64(test, start_and_read(1, LISTED), 1);
    CHECK(test, venue_says(0, true));
    CHECK_EQ_U64(test, start_and_read(1, LISTED), 1);
    CHECK_EQ_U64(test, start_and_read(1, LISTED), 1);
    CHECK(test, venue_says(0, false));
    CHECK_EQ_U64(test, start_and_read(1, LISTED), 0);
}

static void t_a_row_venue_has_not_answered_is_put_at_the_next_start(ctest_t *test) {
    reservations_removal gone;
    CHECK(test, d1_parse_bench_open());
    plain_rows(LISTED);
    CHECK_EQ_U64(test, read_page(0, 0, LISTED), LISTED);
    CHECK(test, venue_says(0, false) && venue_says(2, false));
    CHECK_EQ_U64(test, start_and_read(1, LISTED), 1);
    CHECK(test, venue_says(0, false));
    fx_id(fx_numbered_id(prefix, 3), gone.reservation);
    CHECK_EQ_I64(test, d1_parse_bench_fold(OUTSIDE_FOREIGN_RESERVATIONS_REMOVED, &gone, sizeof gone, true), EVTEST_OK);
    CHECK_EQ_U64(test, start_and_read(1, LISTED), 1);
}

static void t_a_requested_sync_puts_every_row_at_the_next_start(ctest_t *test) {
    sync_run_wanted wanted = {.adapter = SYNC_ADAPTER_D1};
    CHECK(test, settled(LISTED));
    CHECK_EQ_I64(test, d1_parse_bench_fold(BENCH_RUN_WANTED, &wanted, sizeof wanted, true), EVTEST_OK);
    CHECK_EQ_U64(test, start_and_read(1, LISTED), LISTED);
    CHECK_EQ_U64(test, start_and_read(1, LISTED), 0);
}

static void t_a_sync_requested_between_two_pages_puts_the_rest(ctest_t *test) {
    sync_run_wanted wanted = {.adapter = SYNC_ADAPTER_D1};
    CHECK(test, settled(D1_SEEN_BOOKING_PAGE));
    CHECK_EQ_U64(test, read_page(1, 1, 1), 1);
    CHECK(test, venue_says(0, false));
    CHECK_EQ_U64(test, start_and_read(1, D1_SEEN_BOOKING_PAGE), 0);
    CHECK_EQ_U64(test, read_page(1, 1, 1), 0);
    CHECK_EQ_I64(test, d1_parse_bench_fold(BENCH_RUN_WANTED, &wanted, sizeof wanted, true), EVTEST_OK);
    CHECK_EQ_U64(test, read_page(1, 1, 1), 1);
    CHECK_EQ_U64(test, start_and_read(1, D1_SEEN_BOOKING_PAGE), D1_SEEN_BOOKING_PAGE);
}

static void t_a_full_read_cut_by_a_start_is_read_again(ctest_t *test) {
    CHECK(test, settled(D1_SEEN_BOOKING_PAGE));
    CHECK_EQ_U64(test, start_and_read(1, D1_SEEN_BOOKING_PAGE), D1_SEEN_BOOKING_PAGE);
    CHECK_EQ_U64(test, read_page(1, 1, 1), 1);
    CHECK_EQ_U64(test, start_and_read(1, D1_SEEN_BOOKING_PAGE), 0);
}

static void t_an_empty_answer_is_no_full_read(ctest_t *test) {
    CHECK(test, settled(LISTED));
    CHECK_EQ_U64(test, start_and_read(D1_SEEN_FULL_EVERY_S, 0), 0);
    CHECK_EQ_U64(test, start_and_read(1, LISTED), LISTED);
    CHECK_EQ_U64(test, start_and_read(1, LISTED), 0);
}

static void t_the_stream_of_changes_puts_only_what_changed(ctest_t *test) {
    CHECK(test, settled(LISTED));
    CHECK_EQ_U64(test, read_page(1, 0, LISTED), 0);
    CHECK_EQ_U64(test, read_page(1, 1, LISTED), 0);
    rows[2].value[FX_COL_NOTES] = other_notes;
    CHECK_EQ_U64(test, read_page(1, 0, LISTED), 1);
    CHECK_EQ_U64(test, read_page(1, 0, LISTED), 1);
    CHECK(test, venue_says(0, false));
    CHECK_EQ_U64(test, read_page(1, 0, LISTED), 0);
}

static void t_a_refused_row_of_the_stream_is_put_at_every_read(ctest_t *test) {
    CHECK(test, settled(LISTED));
    rows[2].value[FX_COL_NOTES] = other_notes;
    CHECK_EQ_U64(test, read_page(1, 0, LISTED), 1);
    CHECK(test, venue_says(0, true));
    for (uint32_t read = 0; read < 3; read++) CHECK_EQ_U64(test, read_page(1, 0, LISTED), 1);
    CHECK(test, venue_says(0, false));
    CHECK_EQ_U64(test, read_page(1, 0, LISTED), 0);
}

static void t_the_stream_puts_every_row_while_a_full_listing_is_owed(ctest_t *test) {
    sync_run_wanted wanted = {.adapter = SYNC_ADAPTER_D1};
    CHECK(test, settled(LISTED));
    CHECK_EQ_I64(test, d1_parse_bench_fold(BENCH_RUN_WANTED, &wanted, sizeof wanted, true), EVTEST_OK);
    CHECK_EQ_U64(test, read_page(1, 0, LISTED), LISTED);
    CHECK_EQ_U64(test, start_and_read(1, LISTED), LISTED);
    CHECK_EQ_U64(test, read_page(1, 0, LISTED), 0);
    CHECK_EQ_U64(test, start_and_read(D1_SEEN_FULL_EVERY_S, LISTED), LISTED);
}

CTEST_SUITE("d1_parse_start", {"a_start_puts_no_unchanged_reservation", t_a_start_puts_no_unchanged_reservation},
            {"fifty_starts_a_day_put_every_row_four_times", t_fifty_starts_a_day_put_every_row_four_times},
            {"what_changed_while_stopped_is_put", t_what_changed_while_stopped_is_put},
            {"what_was_deleted_while_stopped_is_dropped", t_what_was_deleted_while_stopped_is_dropped},
            {"a_refused_text_is_put_at_every_start", t_a_refused_text_is_put_at_every_start},
            {"a_row_venue_has_not_answered_is_put_at_the_next_start",
             t_a_row_venue_has_not_answered_is_put_at_the_next_start},
            {"a_requested_sync_puts_every_row_at_the_next_start", t_a_requested_sync_puts_every_row_at_the_next_start},
            {"a_sync_requested_between_two_pages_puts_the_rest", t_a_sync_requested_between_two_pages_puts_the_rest},
            {"a_full_read_cut_by_a_start_is_read_again", t_a_full_read_cut_by_a_start_is_read_again},
            {"an_empty_answer_is_no_full_read", t_an_empty_answer_is_no_full_read},
            {"the_stream_of_changes_puts_only_what_changed", t_the_stream_of_changes_puts_only_what_changed},
            {"a_refused_row_of_the_stream_is_put_at_every_read", t_a_refused_row_of_the_stream_is_put_at_every_read},
            {"the_stream_puts_every_row_while_a_full_listing_is_owed",
             t_the_stream_puts_every_row_while_a_full_listing_is_owed})
