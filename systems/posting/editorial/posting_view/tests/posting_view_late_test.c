#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/alert_book/alert_book_write.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_bench.h"

enum { LATE_NOW_UTC = 1800000000, LATE_LIMIT_S = 21600, LATE_POSTS = 5, LATE_AHEAD_UTC = LATE_NOW_UTC + 90000, LATE_BEGUN_UTC = LATE_NOW_UTC - 60 };

static posting_view_bench late_bench;

static void late_put(uint32_t number, int64_t due_utc, int64_t start_utc) {
    const uint8_t channel = number == LATE_POSTS ? 2u : 1u;
    const posting_view_bench_post_spec post = {.num = number, .channel = channel, .state = EDITORIAL_POST_SCHEDULED_STATE, .text = "Blue Party",
                                               .stamp_us = POSTING_VIEW_BENCH_BASE_US, .event_start_utc = start_utc};
    const posting_view_bench_pub_spec pub = {.num = number, .channel = channel, .state = EDITORIAL_PUB_DUE_STATE, .stamp_us = POSTING_VIEW_BENCH_BASE_US};
    posting_view_bench_seed_post(&post);
    posting_view_bench_seed_pub(&pub);
    posting_view_bench_pubs()->records[number - 1u].mode = EDITORIAL_MODE_API;
    posting_view_bench_pubs()->records[number - 1u].due_utc = due_utc;
}

static void late_fill(ctest_t *test) {
    CHECK(test, posting_view_bench_open(&late_bench));
    late_put(1u, LATE_NOW_UTC - LATE_LIMIT_S, LATE_AHEAD_UTC);
    late_put(2u, LATE_NOW_UTC - LATE_LIMIT_S - 1, LATE_AHEAD_UTC);
    late_put(3u, LATE_NOW_UTC - 3600, LATE_BEGUN_UTC);
    late_put(4u, LATE_NOW_UTC - LATE_LIMIT_S - 900, LATE_AHEAD_UTC);
    late_put(5u, LATE_NOW_UTC - LATE_LIMIT_S - 900, LATE_AHEAD_UTC);
    posting_alerts_note_switch(posting_view_bench_alerts(), 1u, true);
    posting_alerts_note_switch(posting_view_bench_alerts(), 2u, true);
}

static bool late_says(ctest_t *test, const char *words) {
    editorial_posting_answered answer;
    memset(&answer, 0, sizeof answer);
    answer.call.ticket = (call_ticket){.conn = 1u, .person = 1u, .caller = 1u};
    answer.call.address = (call_address){.system = 1u, .slot = 1u};
    answer.action = POSTING_TOOL_ALERTS;
    answer.outcome = 1u;
    CHECK_EQ_I64(test, posting_view_bench_render(&late_bench, &answer, NULL, 0), EVTEST_OK);
    return strstr(late_bench.rendered, words) != NULL;
}

static void t_late_one_line_for_each_channel_that_is_off(ctest_t *test) {
    late_fill(test);
    CHECK(test, late_says(test, "alerts: 0 "));
    posting_alerts_note_switch(posting_view_bench_alerts(), 1u, false);
    CHECK(test, late_says(test, "alerts: 1 "));
    CHECK(test, late_says(test, "alert kind=posts_held channel=1 severity=info count=3 reason=3 approved posts are too late"));
    CHECK(test, late_says(test, "; 2 can still go out: "));
    posting_alerts_note_switch(posting_view_bench_alerts(), 2u, false);
    CHECK(test, late_says(test, "alerts: 2 "));
    CHECK(test, late_says(test, "alert kind=posts_held channel=2 severity=info count=1 "));
}

static void t_late_a_correction_or_a_withdrawn_post_is_not_counted(ctest_t *test) {
    late_fill(test);
    posting_alerts_note_switch(posting_view_bench_alerts(), 1u, false);
    posting_view_bench_pubs()->records[1].due_utc = 0;
    posting_view_bench_posts()->entries[2].state = EDITORIAL_POST_WITHDRAWN_STATE;
    CHECK(test, late_says(test, "posts_held channel=1 severity=info count=1 "));
    posting_view_bench_pubs()->records[3].state = EDITORIAL_PUB_LIVE_STATE;
    CHECK(test, late_says(test, "alerts: 0 "));
}

static void t_late_a_channel_that_stopped_has_its_own_alert(ctest_t *test) {
    late_fill(test);
    posting_view_bench_alerts()->records[0] = (posting_alert_record){.kind = POSTING_ALERT_CHANNEL_HALTED, .channel = 1u, .active = 1u, .count = 1u,
                                                                     .last_us = POSTING_VIEW_BENCH_BASE_US};
    CHECK(test, late_says(test, "alerts: 1 "));
    CHECK(test, late_says(test, "channel_halted") && !late_says(test, "posts_held"));
}

CTEST_SUITE("posting_view_late",
            {"one_line_for_each_channel_that_is_off", t_late_one_line_for_each_channel_that_is_off},
            {"a_correction_or_a_withdrawn_post_is_not_counted", t_late_a_correction_or_a_withdrawn_post_is_not_counted},
            {"a_channel_that_stopped_has_its_own_alert", t_late_a_channel_that_stopped_has_its_own_alert})
