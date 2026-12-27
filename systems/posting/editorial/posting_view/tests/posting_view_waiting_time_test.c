#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/rows/rows.h"
#include "lib/view/words/words.h"
#include "systems/posting/editorial/posting_columns/posting_columns.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_waiting_kit.h"

static const uint64_t wait_time_look_conn = 13835058055282163719u;

static posting_view_bench wait_time_bench;
static char wait_time_digits[ROWS_DIGITS_BYTES];

typedef struct wait_time_reply {
    call_reply fixed;
    const unsigned char *tail;
    uint32_t tail_bytes;
    uint32_t events;
    uint32_t replies;
} wait_time_reply;

typedef struct wait_time_cursor {
    const rows_data *data;
    rows_place place;
} wait_time_cursor;

static bool wait_time_find_reply(uint32_t count, wait_time_reply *out) {
    for (uint32_t index = 0u; index < count; index++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (!evtest_output(&wait_time_bench.kit.bench, index, &head, &payload)) return false;
        if (head.kind != EDITORIAL_CALL_REPLY || head.len < CALL_REPLY_BYTES) continue;
        memcpy(&out->fixed, payload, sizeof out->fixed);
        out->tail = payload + CALL_REPLY_BYTES;
        out->tail_bytes = head.len - CALL_REPLY_BYTES;
    }
    return true;
}

static bool wait_time_run(wait_time_reply *out) {
    editorial_posting_answered answer = {.call = {.ticket = {.conn = wait_time_look_conn, .person = 1u, .caller = 1u},
                                                  .address = {.system = 1u, .slot = 1u}},
                                         .action = POSTING_TOOL_WAITING,
                                         .outcome = 1u,
                                         .count = 16u};
    uint32_t count;
    *out = (wait_time_reply){0};
    if (posting_view_bench_render(&wait_time_bench, &answer, NULL, 0u) != EVTEST_OK) return false;
    count = evtest_output_count(&wait_time_bench.kit.bench);
    out->events = count;
    out->replies = posting_view_bench_count(&wait_time_bench, EDITORIAL_CALL_REPLY);
    return wait_time_find_reply(count, out);
}

static bool wait_time_open_data(ctest_t *test, const wait_time_reply *reply, rows_data *data) {
    rows_place bad = {0};
    CHECK_EQ_U64(test, reply->events, 1u);
    CHECK_EQ_U64(test, reply->replies, 1u);
    CHECK_EQ_U64(test, reply->fixed.is_error, 0u);
    CHECK_EQ_U64(test, reply->fixed.overflow, 0u);
    if (reply->tail_bytes == 0u) return false;
    CHECK(test, rows_data_open(data, reply->tail, reply->tail_bytes, &posting_columns_waiting_table));
    CHECK(test, !rows_data_unnamed(data, &bad));
    CHECK(test, !rows_data_idless(data, &bad));
    return true;
}

static void wait_time_expect_cell(ctest_t *test, const wait_time_cursor *cursor,
                                  const char *name, const char *want) {
    core_str_t got = rows_data_text(cursor->data, cursor->place, core_str_from_cstr(name), wait_time_digits);
    if (want == NULL) {
        CHECK(test, got.ptr == NULL);
        return;
    }
    CHECK_EQ_U64(test, got.len, strlen(want));
    if (got.ptr != NULL) CHECK_EQ_MEM(test, got.ptr, got.len, want, strlen(want));
}

typedef struct wait_time_night_want {
    const char *text;
    int64_t start_utc;
    int64_t day;
    int32_t cal_base;
    uint32_t reserved;
} wait_time_night_want;

static void wait_time_check_night(ctest_t *test, const wait_time_night_want *want) {
    wait_time_reply reply;
    rows_data data;
    wait_time_cursor cursor = {.data = &data};
    posting_view_wait_kit_post(1u, 1u, EDITORIAL_POST_DRAFT, want->start_utc - POSTING_VIEW_WAIT_KIT_NOW);
    CHECK(test, wait_time_run(&reply));
    CHECK(test, wait_time_open_data(test, &reply, &data));
    CHECK(test, rows_data_next(&data, &cursor.place));
    wait_time_expect_cell(test, &cursor, "night", want->text);
    CHECK_EQ_I64(test, words_shown_day(want->start_utc, want->cal_base), want->day);
    CHECK(test, !rows_data_next(&data, &cursor.place));
}

static void wait_time_check_zoned_night(ctest_t *test, int64_t start_utc, const char *want, int64_t want_day) {
    rules_zone_set zone = {.std_offset_s = 3600, .dst_offset_s = 7200,
                           .dst_start = {.month = 3u, .hour_utc = 1u},
                           .dst_end = {.month = 10u, .hour_utc = 1u}};
    wait_time_night_want check = {.text = want, .start_utc = start_utc, .day = want_day, .cal_base = 3600};
    CHECK(test, posting_view_bench_open(&wait_time_bench));
    CHECK_EQ_U64(test, rules_apply_zone(posting_view_bench_rules(), &zone), RULES_OK);
    wait_time_check_night(test, &check);
}

static void t_waiting_time_zone_and_calendar_night(ctest_t *test) {
    wait_time_night_want winter_utc = {.text = "20833", .start_utc = 1800081000, .day = 20833, .cal_base = 0};
    wait_time_night_want summer_utc = {.text = "21014", .start_utc = 1815715800, .day = 21014, .cal_base = 0};
    wait_time_check_zoned_night(test, 1800081000, "20834", 20834);
    wait_time_check_zoned_night(test, 1800142200, "20834", 20834);
    wait_time_check_zoned_night(test, 1815715800, "21015", 21015);
    wait_time_check_zoned_night(test, 1815773400, "21015", 21015);
    CHECK(test, posting_view_bench_open(&wait_time_bench));
    wait_time_check_night(test, &winter_utc);
    CHECK(test, posting_view_bench_open(&wait_time_bench));
    wait_time_check_night(test, &summer_utc);
}

static void wait_time_check_leaves_row(ctest_t *test, uint32_t row_idx,
                                       const char *want_leaves, const char *want_words) {
    wait_time_reply reply;
    rows_data data;
    wait_time_cursor cursor = {.data = &data};
    CHECK(test, wait_time_run(&reply));
    CHECK(test, wait_time_open_data(test, &reply, &data));
    for (uint32_t step = 0u; step <= row_idx; step++) CHECK(test, rows_data_next(&data, &cursor.place));
    wait_time_expect_cell(test, &cursor, "leaves", want_leaves);
    wait_time_expect_cell(test, &cursor, "leaves_words", want_words);
}

static void t_waiting_time_leaves_and_words(ctest_t *test) {
    CHECK(test, posting_view_wait_kit_open(&wait_time_bench));
    posting_view_wait_kit_seed_plan(POSTING_VIEW_WAIT_KIT_PLAN_RHYTHM);
    wait_time_check_leaves_row(test, 0u, "1800781200", "2027-01-24 09:00");
    CHECK(test, posting_view_wait_kit_open(&wait_time_bench));
    posting_view_wait_kit_seed_plan(POSTING_VIEW_WAIT_KIT_PLAN_WHOLE_WEEK);
    wait_time_check_leaves_row(test, 0u, "1800860400",
                               "2027-01-24 09:00 with the whole week, at the latest 2027-01-25 07:00");
    wait_time_check_leaves_row(test, 1u, "1800860400",
                               "2027-01-23 09:00 with the whole week, at the latest 2027-01-25 07:00");
    CHECK(test, posting_view_wait_kit_open(&wait_time_bench));
    posting_view_wait_kit_seed_plan(POSTING_VIEW_WAIT_KIT_PLAN_NO_TIME);
    wait_time_check_leaves_row(test, 0u, NULL, "no free time is left before the start");
}

static void t_waiting_time_leaves_scheduled_and_pub(ctest_t *test) {
    CHECK(test, posting_view_wait_kit_open(&wait_time_bench));
    posting_view_wait_kit_state_row(1u, POSTING_VIEW_GROUP_MISSED);
    posting_view_bench_posts()->entries[0].due_utc = 1800003600;
    wait_time_check_leaves_row(test, 0u, "1800003600", "Friday, 15 January 2027 at 09:00");
    CHECK(test, posting_view_wait_kit_open(&wait_time_bench));
    posting_view_wait_kit_seed_plan(POSTING_VIEW_WAIT_KIT_PLAN_HELD);
    wait_time_check_leaves_row(test, 1u, "1800860400", "Monday, 25 January 2027 at 07:00");
    CHECK(test, posting_view_wait_kit_open(&wait_time_bench));
    posting_view_wait_kit_seed_stopped(1u, POSTING_VIEW_WAIT_KIT_STOP_HALTED);
    wait_time_check_leaves_row(test, 0u, "1800000600", "Friday, 15 January 2027 at 08:10");
    CHECK(test, posting_view_wait_kit_open(&wait_time_bench));
    posting_view_wait_kit_text_row(2u, POSTING_VIEW_GROUP_DRAFTS);
    wait_time_check_leaves_row(test, 0u, NULL, NULL);
}

CTEST_SUITE("posting_view_waiting_time",
            {"zone_and_calendar_night", t_waiting_time_zone_and_calendar_night},
            {"leaves_and_words", t_waiting_time_leaves_and_words},
            {"leaves_scheduled_and_pub", t_waiting_time_leaves_scheduled_and_pub})
