#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/alert_book/alert_book_write.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_bench.h"

enum { LEAVING_START_UTC = 1800100000 };

static const char LEAVING_ROW[] = "the message is still online, its deletion waits: the channel is switched off action=resolve"
                                  " pub_id=30000000000000000000000000000001 do=delete it there by hand, then call resolve with outcome not_online";

static posting_view_bench leaving_bench;

static void leaving_open(ctest_t *test, uint8_t post_state, uint8_t operation) {
    const posting_view_bench_post_spec post = {.num = 1u, .channel = 1u, .state = post_state, .text = "Blue Party",
                                               .stamp_us = POSTING_VIEW_BENCH_BASE_US, .event_start_utc = LEAVING_START_UTC};
    const posting_view_bench_pub_spec pub = {.num = 1u, .channel = 1u, .state = EDITORIAL_PUB_LIVE_STATE, .stamp_us = POSTING_VIEW_BENCH_BASE_US};
    pub_follow_state *follow = posting_view_bench_follow();
    CHECK(test, posting_view_bench_open(&leaving_bench));
    posting_view_bench_seed_post(&post);
    posting_view_bench_seed_pub(&pub);
    posting_view_bench_pubs()->records[0].mode = EDITORIAL_MODE_API;
    posting_alerts_note_switch(posting_view_bench_alerts(), 1u, true);
    follow->action_count = 1u;
    follow->actions[0] = (pub_follow_action){.channel = 1u, .operation = operation, .status = PUB_FOLLOW_STATUS_PENDING};
    posting_view_bench_id(follow->actions[0].pub_id, 0x30u, 1u);
}

static bool leaving_says(ctest_t *test, uint8_t action, const char *words) {
    editorial_posting_answered answer;
    memset(&answer, 0, sizeof answer);
    answer.call.ticket = (call_ticket){.conn = 1u, .person = 1u, .caller = 1u};
    answer.call.address = (call_address){.system = 1u, .slot = 1u};
    answer.action = action;
    answer.outcome = 1u;
    CHECK_EQ_I64(test, posting_view_bench_render(&leaving_bench, &answer, NULL, 0), EVTEST_OK);
    return strstr(leaving_bench.rendered, words) != NULL;
}

static void leaving_pause(void) {
    posting_stops_pause(&posting_view_bench_alerts()->stops, 1u, POSTING_VIEW_BENCH_BASE_US, 900u);
}

static void t_leaving_a_channel_that_is_off_is_named_with_the_step(ctest_t *test) {
    leaving_open(test, EDITORIAL_POST_WITHDRAWN_STATE, EDITORIAL_FOLLOW_OP_DELETE);
    CHECK(test, leaving_says(test, POSTING_TOOL_WAITING, "waiting: 0"));
    CHECK(test, leaving_says(test, POSTING_TOOL_ALERTS, "alerts: 0 "));
    posting_alerts_note_switch(posting_view_bench_alerts(), 1u, false);
    CHECK(test, leaving_says(test, POSTING_TOOL_WAITING, LEAVING_ROW));
    CHECK(test, leaving_says(test, POSTING_TOOL_WAITING, "waiting: 1"));
    CHECK(test, leaving_says(test, POSTING_TOOL_ALERTS, "alerts: 1 "));
    CHECK(test, leaving_says(test, POSTING_TOOL_ALERTS, " severity=person reason=the post was withdrawn; the message is still online"));
    CHECK(test, leaving_says(test, POSTING_TOOL_ALERTS, " action=resolve pub_id=30000000000000000000000000000001 do=delete it there by hand"));
    CHECK(test, leaving_says(test, POSTING_TOOL_WAITING_ALL, "posts_stopped"));
}

static void t_leaving_a_pause_without_a_known_place_asks_a_person(ctest_t *test) {
    leaving_open(test, EDITORIAL_POST_WITHDRAWN_STATE, EDITORIAL_FOLLOW_OP_DELETE);
    leaving_pause();
    CHECK(test, leaving_says(test, POSTING_TOOL_WAITING, "the channel asked for a pause action=resolve pub_id=30000000000000000000000000000001"));
    CHECK(test, leaving_says(test, POSTING_TOOL_ALERTS, " severity=person reason=the post was withdrawn; the message is still online"));
    CHECK(test, leaving_says(test, POSTING_TOOL_WAITING_ALL, "changes_paused"));
}

static void t_leaving_a_halted_channel_names_the_message_once(ctest_t *test) {
    posting_alert_record *record;
    leaving_open(test, EDITORIAL_POST_WITHDRAWN_STATE, EDITORIAL_FOLLOW_OP_DELETE);
    record = &posting_view_bench_alerts()->records[0];
    *record = (posting_alert_record){.kind = POSTING_ALERT_CHANNEL_HALTED, .channel = 1u, .active = 1u, .count = 1u,
                                     .last_us = POSTING_VIEW_BENCH_BASE_US};
    posting_view_bench_id(record->post_id, 0x10u, 1u);
    CHECK(test, leaving_says(test, POSTING_TOOL_ALERTS, "alerts: 1 "));
    posting_view_bench_id(record->post_id, 0x10u, 2u);
    CHECK(test, leaving_says(test, POSTING_TOOL_ALERTS, "alerts: 2 "));
}

static void t_leaving_a_message_with_an_alert_is_named_once(ctest_t *test) {
    posting_alert_record *record;
    leaving_open(test, EDITORIAL_POST_WITHDRAWN_STATE, EDITORIAL_FOLLOW_OP_DELETE);
    posting_alerts_note_switch(posting_view_bench_alerts(), 1u, false);
    record = &posting_view_bench_alerts()->records[0];
    *record = (posting_alert_record){.kind = POSTING_ALERT_PUB_ATTENTION, .channel = 1u, .active = 1u, .count = 1u,
                                     .last_us = POSTING_VIEW_BENCH_BASE_US};
    posting_view_bench_id(record->subject, 0x30u, 1u);
    posting_view_bench_id(record->post_id, 0x10u, 1u);
    CHECK(test, leaving_says(test, POSTING_TOOL_ALERTS, "alerts: 1 "));
}

static void t_leaving_a_deletion_on_its_way_is_not_held(ctest_t *test) {
    leaving_open(test, EDITORIAL_POST_WITHDRAWN_STATE, EDITORIAL_FOLLOW_OP_DELETE);
    posting_alerts_note_switch(posting_view_bench_alerts(), 1u, false);
    posting_view_bench_follow()->actions[0].status = PUB_FOLLOW_STATUS_IN_FLIGHT;
    CHECK(test, leaving_says(test, POSTING_TOOL_WAITING, "waiting: 0"));
    CHECK(test, leaving_says(test, POSTING_TOOL_ALERTS, "alerts: 0 "));
}

static void t_leaving_a_paused_correction_waits(ctest_t *test) {
    leaving_open(test, EDITORIAL_POST_SCHEDULED_STATE, EDITORIAL_FOLLOW_OP_EDIT);
    posting_view_bench_pubs()->records[0].state = EDITORIAL_PUB_DUE_STATE;
    leaving_pause();
    CHECK(test, leaving_says(test, POSTING_TOOL_WAITING, "state=waits, the channel asked for a pause action=none do=nothing: Simple sends the new"
                                                         " text by itself after the pause"));
    CHECK(test, leaving_says(test, POSTING_TOOL_ALERTS, "alerts: 0 "));
}

CTEST_SUITE("posting_view_leaving",
            {"a_channel_that_is_off_is_named_with_the_step", t_leaving_a_channel_that_is_off_is_named_with_the_step},
            {"a_pause_without_a_known_place_asks_a_person", t_leaving_a_pause_without_a_known_place_asks_a_person},
            {"a_halted_channel_names_the_message_once", t_leaving_a_halted_channel_names_the_message_once},
            {"a_message_with_an_alert_is_named_once", t_leaving_a_message_with_an_alert_is_named_once},
            {"a_deletion_on_its_way_is_not_held", t_leaving_a_deletion_on_its_way_is_not_held},
            {"a_paused_correction_waits", t_leaving_a_paused_correction_waits})
