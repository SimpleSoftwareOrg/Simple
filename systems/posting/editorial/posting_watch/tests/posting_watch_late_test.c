#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/alert_book/alert_book_write.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_bench.h"
#include "systems/posting/shared/posting_keys/posting_keys.h"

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
    CHECK(test, late_says(test, "alert kind=posts_held channel=1 severity=info count=4 reason=1 approved post waits"));
    CHECK(test, late_says(test, ", and 3 approved posts are too late"));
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
    CHECK(test, late_says(test, "posts_held channel=1 severity=info count=2 "));
    posting_view_bench_pubs()->records[0].state = EDITORIAL_PUB_LIVE_STATE;
    posting_view_bench_pubs()->records[3].state = EDITORIAL_PUB_LIVE_STATE;
    CHECK(test, late_says(test, "alerts: 0 "));
}

static void late_seed_online_edit(uint32_t post_num, uint8_t channel, int64_t start_utc) {
    uint32_t live_slot = post_num * 2u - 2u;
    uint32_t edit_slot = live_slot + 1u;
    const posting_view_bench_post_spec post = {.num = post_num, .channel = channel, .state = EDITORIAL_POST_SCHEDULED_STATE,
                                               .text = "Edited", .stamp_us = POSTING_VIEW_BENCH_BASE_US, .event_start_utc = start_utc};
    posting_view_bench_seed_post(&post);
    posting_view_bench_pubs()->records[live_slot] = (publications_record){.channel = channel, .revision = 1u, .state = EDITORIAL_PUB_LIVE_STATE,
                                                                          .mode = EDITORIAL_MODE_API};
    memcpy(posting_view_bench_pubs()->records[live_slot].post_id, posting_view_bench_posts()->entries[post_num - 1u].post_id, EDITORIAL_ID_BYTES);
    posting_view_bench_id(posting_view_bench_pubs()->records[live_slot].pub_id, 0x30u, live_slot + 1u);
    posting_view_bench_pubs()->records[edit_slot] = (publications_record){.channel = channel, .revision = 2u, .state = EDITORIAL_PUB_DUE_STATE,
                                                                          .mode = EDITORIAL_MODE_API, .due_utc = 0};
    memcpy(posting_view_bench_pubs()->records[edit_slot].post_id, posting_view_bench_posts()->entries[post_num - 1u].post_id, EDITORIAL_ID_BYTES);
    posting_view_bench_id(posting_view_bench_pubs()->records[edit_slot].pub_id, 0x30u, edit_slot + 1u);
    posting_view_bench_content()->pubs[live_slot] = (posting_book_pub){.used = 1u, .channel = channel, .revision = 1u,
                                                                       .state = EDITORIAL_PUB_LIVE_STATE, .mode = EDITORIAL_MODE_API};
    memcpy(posting_view_bench_content()->pubs[live_slot].post_id, posting_view_bench_posts()->entries[post_num - 1u].post_id, EDITORIAL_ID_BYTES);
    memcpy(posting_view_bench_content()->pubs[live_slot].pub_id, posting_view_bench_pubs()->records[live_slot].pub_id, EDITORIAL_ID_BYTES);
    posting_view_bench_follow()->actions[post_num - 1u] = (pub_follow_action){.channel = channel, .operation = EDITORIAL_FOLLOW_OP_EDIT,
                                                                              .status = PUB_FOLLOW_STATUS_PENDING};
    memcpy(posting_view_bench_follow()->actions[post_num - 1u].pub_id, posting_view_bench_pubs()->records[edit_slot].pub_id, EDITORIAL_ID_BYTES);
    posting_view_bench_follow()->action_count = post_num;
    posting_view_bench_pubs()->count = edit_slot + 1u;
}

static void late_open_counts(ctest_t *test) {
    CHECK(test, posting_view_bench_open(&late_bench));
    posting_alerts_note_switch(posting_view_bench_alerts(), 1u, false);
    posting_alerts_note_switch(posting_view_bench_alerts(), 2u, false);
}

static void t_late_zero_one_two_waiting_posts(ctest_t *test) {
    late_open_counts(test);
    CHECK(test, late_says(test, "alerts: 0 "));
    late_put(1u, LATE_NOW_UTC + 10, LATE_AHEAD_UTC);
    CHECK(test, late_says(test, "alerts: 0 "));
    posting_view_bench_pubs()->records[0].due_utc = LATE_NOW_UTC;
    CHECK(test, late_says(test, "count=1 reason=1 approved post waits"));
    CHECK(test, late_says(test, "action=switch_set channel=1 "));
    late_put(2u, LATE_NOW_UTC - 10, LATE_AHEAD_UTC);
    CHECK(test, late_says(test, "count=2 reason=2 approved posts wait"));
}

static void t_late_one_correction_alone_and_both(ctest_t *test) {
    late_open_counts(test);
    late_seed_online_edit(1u, 1u, LATE_AHEAD_UTC);
    CHECK(test, late_says(test, "alerts: 1 "));
    CHECK(test, late_says(test, "count=1 reason=1 approved correction waits"));
    CHECK(test, late_says(test, "action=switch_set channel=1 "));
    late_put(3u, LATE_NOW_UTC - 10, LATE_AHEAD_UTC);
    CHECK(test, late_says(test, "count=2 reason=1 approved post waits"));
    CHECK(test, late_says(test, " and 1 correction"));
}

static void t_late_one_too_late_one_not_and_two_channels(ctest_t *test) {
    late_open_counts(test);
    late_put(1u, LATE_NOW_UTC - 10, LATE_AHEAD_UTC);
    late_put(2u, LATE_NOW_UTC - LATE_LIMIT_S - 10, LATE_AHEAD_UTC);
    late_put(3u, LATE_NOW_UTC - 10, LATE_AHEAD_UTC);
    posting_view_bench_posts()->entries[2].channel = 2u;
    posting_view_bench_pubs()->records[2].channel = 2u;
    CHECK(test, late_says(test, "alerts: 2 "));
    CHECK(test, late_says(test, "channel=1 severity=info count=2 reason=1 approved post waits"));
    CHECK(test, late_says(test, ", and 1 approved post is too late"));
    CHECK(test, late_says(test, "channel=2 severity=info count=1 reason=1 approved post waits"));
}

static void t_late_edit_no_key_and_deletion_separate(ctest_t *test) {
    late_open_counts(test);
    posting_alerts_note_switch(posting_view_bench_alerts(), 1u, true);
    posting_view_bench_content()->channels[0].has_desc = 1u;
    posting_view_bench_content()->channels[0].desc = (editorial_channel_desc){.channel = 1u, .service = 1u, .mode = EDITORIAL_MODE_API, .enabled = 1u};
    posting_view_bench_alerts()->keys[POSTING_KEYS_TELEGRAM_BOT_LIVE - 1u].state = POSTING_ALERTS_KEY_MISSING;
    late_seed_online_edit(1u, 1u, LATE_AHEAD_UTC);
    CHECK(test, late_says(test, "alerts: 1 "));
    CHECK(test, late_says(test, "the key of this channel is missing on the server"));
    CHECK(test, late_says(test, "action=show channel=1 do=put the key for this channel in place on the server"));
    posting_view_bench_follow()->actions[0].operation = EDITORIAL_FOLLOW_OP_DELETE;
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
            {"zero_one_two_waiting_posts", t_late_zero_one_two_waiting_posts},
            {"one_correction_alone_and_both", t_late_one_correction_alone_and_both},
            {"one_too_late_one_not_and_two_channels", t_late_one_too_late_one_not_and_two_channels},
            {"edit_no_key_and_deletion_separate", t_late_edit_no_key_and_deletion_separate},
            {"a_channel_that_stopped_has_its_own_alert", t_late_a_channel_that_stopped_has_its_own_alert})
