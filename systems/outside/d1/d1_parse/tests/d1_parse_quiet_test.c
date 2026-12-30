#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/d1/d1_parse/tests/d1_parse_bench.h"

enum { LISTED = 3, HOUR_S = 3600, SIX_HOURS_S = 21600, CALM = -1 };

static const char prefix[] = "c0c1c2c3-d0d1-4e0e-9f0f-00000000";
static fx_row rows[LISTED];
static unsigned char fact[sizeof(reservations_core) + RESERVATIONS_TEXTS_TAIL_MAX];

static uint32_t puts_made(void) { return d1_parse_bench_count(OUTSIDE_FOREIGN_RESERVATIONS_PUT); }

static void rows_of(int changed, const char *notes) {
    for (int index = 0; index < LISTED; index++) {
        rows[index] = fx_resv_row(fx_quoted(fx_numbered_id(prefix, (size_t)index + 1u)));
        if (index == changed) rows[index].value[FX_COL_NOTES] = notes;
    }
}

static uint32_t listed_rows(void) {
    d1_arg_page arg;
    uint8_t done[D1_DONE_BYTES];
    memset(&arg, 0, sizeof arg);
    arg.flags = D1_PAGE_GAPS_OK;
    if (bench_call_done(D1_OP_RESV_ALL, &arg, fx_answer(rows, LISTED), done) != OUTCALL_OUTCOME_OK) return UINT32_MAX;
    return puts_made();
}

static uint32_t list_after(int64_t seconds, int changed, const char *notes) {
    d1_parse_bench_later(seconds);
    rows_of(changed, notes);
    return listed_rows();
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

static bool settled(void) {
    bool taken = d1_parse_bench_open() && list_after(0, CALM, NULL) == LISTED;
    for (uint32_t nth = 0; nth < LISTED; nth++) taken = taken && venue_says(nth, false);
    return taken;
}

static void t_an_unchanged_reservation_is_left_out_for_six_hours(ctest_t *test) {
    outcall_result first;
    outcall_result second;
    CHECK(test, settled() && bench_result(&first));
    for (uint32_t hour = 1; hour < SIX_HOURS_S / HOUR_S; hour++) CHECK_EQ_U64(test, list_after(HOUR_S, CALM, NULL), 0);
    CHECK(test, bench_result(&second));
    CHECK_EQ_U64(test, second.commands, first.commands);
    CHECK_EQ_MEM(test, second.done_arg, sizeof second.done_arg, first.done_arg, sizeof first.done_arg);
    CHECK_EQ_U64(test, list_after(HOUR_S, CALM, NULL), LISTED);
    CHECK_EQ_U64(test, list_after(1, CALM, NULL), 0);
}

static void t_a_changed_reservation_is_put_alone(ctest_t *test) {
    CHECK(test, settled());
    CHECK_EQ_U64(test, list_after(HOUR_S, 1, "\"Друга маса\""), 1);
    CHECK(test, venue_says(0, false));
    CHECK_EQ_U64(test, list_after(HOUR_S, 1, "\"Друга маса\""), 0);
}

static void t_a_refused_reservation_text_is_put_again_at_every_hourly_listing(ctest_t *test) {
    CHECK(test, settled());
    CHECK_EQ_U64(test, list_after(HOUR_S, 1, "\"Друга маса\""), 1);
    CHECK(test, venue_says(0, true));
    CHECK_EQ_U64(test, list_after(HOUR_S - 1, 1, "\"Друга маса\""), 0);
    CHECK_EQ_U64(test, list_after(1, 1, "\"Друга маса\""), 1);
    CHECK_EQ_U64(test, list_after(HOUR_S, 1, "\"Друга маса\""), 1);
    CHECK(test, venue_says(0, false));
    CHECK_EQ_U64(test, list_after(HOUR_S, 1, "\"Друга маса\""), 0);
}

static void t_a_refused_reservation_is_put_again_at_every_hourly_listing(ctest_t *test) {
    CHECK(test, d1_parse_bench_open());
    CHECK_EQ_U64(test, list_after(0, CALM, NULL), LISTED);
    CHECK(test, venue_says(0, false) && venue_says(2, false));
    CHECK_EQ_U64(test, list_after(HOUR_S, CALM, NULL), 1);
    CHECK_EQ_U64(test, list_after(HOUR_S, CALM, NULL), 1);
    CHECK(test, venue_says(0, false));
    CHECK_EQ_U64(test, list_after(HOUR_S, CALM, NULL), 0);
}

static void t_a_reservation_venue_lost_is_put_again(ctest_t *test) {
    reservations_removal gone;
    CHECK(test, settled());
    fx_id(fx_numbered_id(prefix, 2), gone.reservation);
    CHECK_EQ_I64(test, d1_parse_bench_fold(OUTSIDE_FOREIGN_RESERVATIONS_REMOVED, &gone, sizeof gone, true), EVTEST_OK);
    CHECK_EQ_U64(test, list_after(HOUR_S, CALM, NULL), 1);
}

static void t_a_cancelled_reservation_is_left_out_with_its_time(ctest_t *test) {
    CHECK(test, settled());
    rows_of(CALM, NULL);
    rows[1].value[FX_COL_STATUS] = "\"cancelled\"";
    rows[1].value[FX_COL_CANCELLED] = "\"2027-01-14T10:00:00.000Z\"";
    d1_parse_bench_later(HOUR_S);
    CHECK_EQ_U64(test, listed_rows(), 1);
    CHECK_EQ_U64(test, d1_parse_bench_count(OUTSIDE_FOREIGN_RESERVATIONS_PUT_CANCELLED), 1);
    CHECK(test, venue_says(0, false));
    d1_parse_bench_later(HOUR_S);
    CHECK_EQ_U64(test, listed_rows(), 0);
    CHECK_EQ_U64(test, d1_parse_bench_count(OUTSIDE_FOREIGN_RESERVATIONS_PUT_CANCELLED), 0);
    rows[1].value[FX_COL_CANCELLED] = "\"2027-01-14T10:00:07.000Z\"";
    CHECK_EQ_U64(test, listed_rows(), 1);
    CHECK_EQ_U64(test, d1_parse_bench_count(OUTSIDE_FOREIGN_RESERVATIONS_PUT_CANCELLED), 1);
}

static void t_a_requested_sync_puts_every_reservation_once(ctest_t *test) {
    sync_run_wanted wanted = {.adapter = SYNC_ADAPTER_D1};
    CHECK(test, settled());
    CHECK_EQ_I64(test, d1_parse_bench_fold(BENCH_RUN_WANTED, &wanted, sizeof wanted, true), EVTEST_OK);
    CHECK_EQ_U64(test, list_after(HOUR_S, CALM, NULL), LISTED);
    CHECK_EQ_U64(test, list_after(HOUR_S, CALM, NULL), 0);
}

static void t_the_changed_stream_puts_every_row_before_a_full_listing(ctest_t *test) {
    d1_arg_changed arg;
    fx_row changed = fx_changed_row(fx_quoted(fx_resv_one), "\"2027-01-14T09:07:00.250\"");
    memset(&arg, 0, sizeof arg);
    arg.from_ms = 1;
    CHECK(test, d1_parse_bench_open());
    for (uint32_t pull = 0; pull < 2; pull++) {
        CHECK_EQ_U64(test, d1_parse_bench_call(D1_OP_RESV_CHANGED, &arg, BENCH_HTTP_OK, fx_answer(&changed, 1)), OUTCALL_OUTCOME_OK);
        CHECK_EQ_U64(test, puts_made(), 1);
        CHECK(test, venue_says(0, false));
    }
}

CTEST_SUITE("d1_parse_quiet",
            {"an_unchanged_reservation_is_left_out_for_six_hours", t_an_unchanged_reservation_is_left_out_for_six_hours},
            {"a_changed_reservation_is_put_alone", t_a_changed_reservation_is_put_alone},
            {"a_refused_reservation_text_is_put_again_at_every_hourly_listing",
             t_a_refused_reservation_text_is_put_again_at_every_hourly_listing},
            {"a_refused_reservation_is_put_again_at_every_hourly_listing",
             t_a_refused_reservation_is_put_again_at_every_hourly_listing},
            {"a_reservation_venue_lost_is_put_again", t_a_reservation_venue_lost_is_put_again},
            {"a_cancelled_reservation_is_left_out_with_its_time", t_a_cancelled_reservation_is_left_out_with_its_time},
            {"a_requested_sync_puts_every_reservation_once", t_a_requested_sync_puts_every_reservation_once},
            {"the_changed_stream_puts_every_row_before_a_full_listing",
             t_the_changed_stream_puts_every_row_before_a_full_listing})
