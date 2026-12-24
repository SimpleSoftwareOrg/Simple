#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/system/tests/posting_approval_kit.h"
#include "systems/posting/system/tests/posting_sheet_kit.h"
#include "systems/venue/calendar/catalog/calendar_catalog.h"

enum { PAUSE_BOT = 1, PAUSE_NOON = 12, PAUSE_BUSY = 42, PAUSE_NEIGHBOUR = 43, PAUSE_EVENT_S = 6 * 3600, PAUSE_BEGINS_S = 5400,
       PAUSE_LONG_S = 3600, PAUSE_SHORT_S = 600, PAUSE_LOCAL_S = 7200, PAUSE_TURNS = 120, PAUSE_TURN_S = 60, PAUSE_WORDS = 256 };

static const char PAUSE_AT_NOON[] = "after approve: it goes out by itself on Friday, 15 January 2027 at 12:00\n";

static char pause_sheet[SHEET_KIT_TEXT];
static char pause_hash[SHEET_KIT_HEX + 1];

static int64_t pause_clock(void) {
    return POSTING_BENCH_START_UTC + (int64_t)approval_kit_bench()->tick_at_s;
}

static void pause_pass(ctest_t *test, uint32_t seconds) {
    sheet_kit_done(test, e2e_tick_kind(approval_kit_bench(), EDITORIAL_CLOCK_TICK, seconds));
    sheet_kit_done(test, e2e_tick_channels(approval_kit_bench(), 1));
}

static void pause_read(ctest_t *test) {
    sheet_kit_read(test, pause_sheet);
    memcpy(pause_hash, sheet_kit_hash(), SHEET_KIT_HEX);
}

static bool pause_says(const char *words) {
    return strstr(pause_sheet, words) != NULL;
}

static void pause_draft(ctest_t *test, uint32_t num, const char *text) {
    const e2e_post_spec spec = {.num = num, .channel = PAUSE_BOT, .mode = 1, .text = text, .event_after_s = PAUSE_EVENT_S};
    sheet_kit_done(test, e2e_send_draft(approval_kit_bench(), &spec));
}

static void pause_open(ctest_t *test) {
    const editorial_rule_cadence_set rhythm = {.lead_s = 3u * 86400u, .max_per_day = 4, .channel = PAUSE_BOT, .pref_hour = PAUSE_NOON};
    approval_kit_open(test, PAUSE_BOT, SHEET_KIT_CAN);
    sheet_kit_starts_at(test, POSTING_BENCH_START_UTC + PAUSE_EVENT_S);
    sheet_kit_done(test, e2e_set_route(approval_kit_bench(), SHEET_KIT_ROUTE, PAUSE_BOT, "en"));
    sheet_kit_done(test, posting_bench_step(approval_kit_bench(), EDITORIAL_RULE_CADENCE_SET, &rhythm, sizeof rhythm));
    sheet_kit_batch(test, PAUSE_BOT, 1);
}

static int64_t pause_begins(ctest_t *test, uint32_t wait_s) {
    char body[96];
    const e2e_answer_spec busy = {.status = 429, .exchanged = 1, .body = body};
    const e2e_post_spec spec = {.num = PAUSE_BUSY, .channel = PAUSE_BOT, .mode = 1, .text = "Doors are open",
                                .due_utc = pause_clock() + PAUSE_BEGINS_S};
    int64_t ends_utc;
    (void)snprintf(body, sizeof body, "{\"ok\":false,\"error_code\":429,\"parameters\":{\"retry_after\":%u}}", (unsigned)wait_s);
    sheet_kit_done(test, e2e_schedule_to_due(approval_kit_bench(), &spec));
    for (uint32_t turn = 0; turn < PAUSE_TURNS && approval_kit_calls() == 0u; turn++) pause_pass(test, PAUSE_TURN_S);
    CHECK_EQ_U64(test, approval_kit_calls(), 1u);
    sheet_kit_done(test, e2e_answer_latest_go(approval_kit_bench(), &busy));
    ends_utc = pause_clock() + (int64_t)wait_s;
    e2e_drain_editorial(approval_kit_bench(), 3);
    return ends_utc;
}

static void pause_named(ctest_t *test, int64_t ends_utc) {
    const int64_t local = ends_utc + PAUSE_LOCAL_S;
    char words[PAUSE_WORDS];
    (void)snprintf(words, sizeof words, "after approve: it goes out by itself when the pause that this channel asked for is over, if that is in time,"
                   " at the earliest on Friday, 15 January 2027 at %02u:%02u\n", (unsigned)(local / 3600 % 24), (unsigned)(local / 60 % 60));
    CHECK(test, pause_says(words));
}

static void t_the_sheet_of_a_new_post_names_a_pause_that_outlasts_its_time(ctest_t *test) {
    int64_t ends_utc;
    pause_open(test);
    pause_draft(test, APPROVAL_KIT_EVENT, "Come and dance");
    ends_utc = pause_begins(test, PAUSE_LONG_S);
    pause_read(test); fprintf(stderr, "clock %lld ends %lld\n%s\n", (long long)pause_clock(), (long long)ends_utc, pause_sheet);
    pause_named(test, ends_utc);
    CHECK(test, sheet_kit_give_back(test, pause_hash, false)); fprintf(stderr, "%s\n", approval_kit_reply());
    while (pause_clock() < ends_utc - PAUSE_TURN_S) pause_pass(test, PAUSE_TURN_S);
    CHECK_EQ_U64(test, approval_kit_calls(), 1u);
    CHECK_EQ_U64(test, e2e_area_count_request_text(approval_kit_bench(), "Come and dance"), 0u);
    for (uint32_t turn = 0; turn < 60; turn++) pause_pass(test, PAUSE_TURN_S);
    fprintf(stderr, "calls %u text %u\n", approval_kit_calls(), e2e_area_count_request_text(approval_kit_bench(), "Come and dance"));
}

CTEST_SUITE("posting_pause_system",
            {"a_new_post_names_a_pause_that_outlasts_its_time", t_the_sheet_of_a_new_post_names_a_pause_that_outlasts_its_time})
