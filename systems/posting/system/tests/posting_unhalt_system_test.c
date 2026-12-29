#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "systems/posting/foreign/posting_foreign.h"
#include "systems/posting/system/tests/posting_e2e_helpers.h"

enum { UNHALT_SYS_CHANNEL = 1, UNHALT_SYS_READER = 10, UNHALT_SYS_DRIVER_NO_SECRET = 6, UNHALT_SYS_LATER_START_S = 100000 };

static const char unhalt_sys_live[] =
    "{\"ok\":true,\"result\":{\"message_id\":42,\"chat\":{\"id\":-1009998887776,\"type\":\"channel\"}}}";
static const char unhalt_sys_revoked[] = "{\"ok\":false,\"error_code\":401,\"description\":\"Unauthorized\"}";
static posting_bench unhalt_sys_bench;
static unsigned char unhalt_sys_buf[1024];

static void unhalt_sys_open_rows(ctest_t *test, bool leaves_rows_open) {
    e2e_chan_spec chan = {.channel = UNHALT_SYS_CHANNEL, .mode = 1u, .outcome_class = 2u, .service = 1u, .flags = 3u};
    ev_started started = {.starts = 1u};
    editorial_posting_editor_set reader = {.person = UNHALT_SYS_READER, .role = 1u};
    CHECK(test, e2e_open(&unhalt_sys_bench));
    unhalt_sys_bench.leaves_rows_open = leaves_rows_open;
    CHECK_EQ_I64(test, posting_bench_step(&unhalt_sys_bench, EV_KIND_STARTED, &started, sizeof started), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_set_channel(&unhalt_sys_bench, &chan), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_set_route_id(&unhalt_sys_bench, UNHALT_SYS_CHANNEL, 1u, "-1009998887776"), EVSTEP_DONE);
    CHECK_EQ_I64(test, posting_bench_step(&unhalt_sys_bench, EDITORIAL_POSTING_EDITOR_SET, &reader, sizeof reader),
                 EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_set_switch(&unhalt_sys_bench, UNHALT_SYS_CHANNEL, 1u), EVSTEP_DONE);
}

static void unhalt_sys_open(ctest_t *test) {
    unhalt_sys_open_rows(test, false);
}

static uint32_t unhalt_sys_start_s;

static void unhalt_sys_due(ctest_t *test, uint32_t num, const char *text) {
    e2e_post_spec post = {.num = num, .channel = UNHALT_SYS_CHANNEL, .mode = 1u, .text = text, .event_after_s = unhalt_sys_start_s};
    post.due_utc = POSTING_BENCH_START_UTC + (int64_t)unhalt_sys_bench.tick_at_s + 50;
    CHECK_EQ_I64(test, e2e_schedule_to_due(&unhalt_sys_bench, &post), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_tick_channels(&unhalt_sys_bench, 1u), EVSTEP_DONE);
}

static void unhalt_sys_answer(ctest_t *test, uint16_t status, uint8_t outcome, const char *body) {
    e2e_answer_spec answer = {.status = status, .outcome = outcome, .body = body};
    answer.exchanged = outcome == UNHALT_SYS_DRIVER_NO_SECRET ? 0u : 1u;
    CHECK_EQ_I64(test, e2e_answer_latest_go(&unhalt_sys_bench, &answer), EVSTEP_DONE);
    e2e_drain_editorial(&unhalt_sys_bench, 3u);
}

static void unhalt_sys_no_key(ctest_t *test) {
    unhalt_sys_answer(test, 0u, UNHALT_SYS_DRIVER_NO_SECRET, "");
}

static void unhalt_sys_on(ctest_t *test) {
    CHECK_EQ_I64(test, e2e_set_switch(&unhalt_sys_bench, UNHALT_SYS_CHANNEL, 1u), EVSTEP_DONE);
}

static uint32_t unhalt_sys_requests(void) {
    return e2e_area_count_kind(&unhalt_sys_bench, CHANNELS_OUTCALL_REQUEST);
}

static uint32_t unhalt_sys_open_alerts(uint8_t reason) {
    const posting_alerts_state *alerts = posting_bench_alerts(&unhalt_sys_bench);
    uint32_t found = 0;
    for (uint32_t slot = 0; slot < POSTING_ALERTS_CAP; slot++) {
        const posting_alert_record *record = &alerts->records[slot];
        if (record->active == 0u || record->kind != POSTING_ALERT_CHANNEL_HALTED) continue;
        found += record->reason == reason && record->channel == UNHALT_SYS_CHANNEL ? 1u : 100u;
    }
    return found;
}

static uint8_t unhalt_sys_state(uint32_t num, uint32_t revision) {
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    const publications_record *record;
    e2e_pub_id_of(num, revision, UNHALT_SYS_CHANNEL, pub_id);
    record = publications_by_id(posting_bench_pubs(&unhalt_sys_bench), pub_id);
    return record == NULL ? 0u : record->state;
}

static void unhalt_sys_tool(ctest_t *test, uint16_t tool, const char *args) {
    call_request request = {.starts = 1u, .address = {.system = 1u, .slot = EDITORIAL_SCOPE}};
    uint32_t length = 0;
    while (args[length] != '\0') length++;
    request.ticket = (call_ticket){.conn = 9000u, .person = UNHALT_SYS_READER, .tool = tool, .caller = 1u};
    request.args_bytes = length;
    memcpy(unhalt_sys_buf, &request, sizeof request);
    memcpy(unhalt_sys_buf + sizeof request, args, length);
    CHECK_EQ_I64(test, posting_bench_routed(&unhalt_sys_bench, POSTING_FOREIGN_CALL_REQUEST_7, unhalt_sys_buf,
                                            (uint32_t)sizeof request + length), EVSTEP_DONE);
}

static bool unhalt_sys_said(const char *needle) {
    size_t length = strlen(needle);
    for (uint32_t index = 0; index < unhalt_sys_bench.record_count; index++) {
        const posting_bench_record *record = &unhalt_sys_bench.records[index];
        if (record->head.kind != EDITORIAL_CALL_REPLY) continue;
        for (size_t pos = CALL_REPLY_BYTES; pos + length <= record->head.len; pos++) {
            if (memcmp(record->payload + pos, needle, length) == 0) return true;
        }
    }
    return false;
}

static void unhalt_sys_show(ctest_t *test, uint32_t num) {
    char args[80];
    (void)snprintf(args, sizeof args, "{\"post_id\":\"100000000000000000000000%08x\"}", num);
    unhalt_sys_tool(test, POSTING_TOOL_SHOW, args);
}

static void t_unhalt_sys_waiting_post_leaves_after_on(ctest_t *test) {
    unhalt_sys_open(test);
    unhalt_sys_due(test, 41u, "An invented evening");
    unhalt_sys_no_key(test);
    CHECK_EQ_U64(test, unhalt_sys_state(41u, 1u), EDITORIAL_PUB_IN_FLIGHT_STATE);
    CHECK_EQ_I64(test, e2e_tick_channels(&unhalt_sys_bench, 600u), EVSTEP_DONE);
    CHECK_EQ_U64(test, unhalt_sys_requests(), 1u);
    unhalt_sys_on(test);
    CHECK_EQ_I64(test, e2e_tick_channels(&unhalt_sys_bench, 1u), EVSTEP_DONE);
    CHECK_EQ_U64(test, unhalt_sys_requests(), 2u);
    unhalt_sys_answer(test, 200u, 0u, unhalt_sys_live);
    CHECK_EQ_U64(test, unhalt_sys_state(41u, 1u), EDITORIAL_PUB_LIVE_STATE);
    unhalt_sys_on(test);
    CHECK(test, posting_bench_restart(&unhalt_sys_bench));
    CHECK_EQ_I64(test, e2e_tick_channels(&unhalt_sys_bench, 600u), EVSTEP_DONE);
    CHECK_EQ_U64(test, unhalt_sys_requests(), 2u);
}

static void t_unhalt_sys_words_of_a_stopped_post(ctest_t *test) {
    static const char words[] = "waiting, the channel is stopped: not configured";
    unhalt_sys_open(test);
    unhalt_sys_due(test, 42u, "An invented evening");
    unhalt_sys_no_key(test);
    unhalt_sys_tool(test, POSTING_TOOL_WAITING, "{}");
    CHECK(test, unhalt_sys_said(words));
    CHECK(test, unhalt_sys_said("action=switch_set channel=1"));
    unhalt_sys_show(test, 42u);
    CHECK(test, unhalt_sys_said(words));
    unhalt_sys_tool(test, POSTING_TOOL_WHERE, "{\"event_id\":\"2000000000000000000000000000002a\"}");
    CHECK(test, unhalt_sys_said(words));
    unhalt_sys_tool(test, POSTING_TOOL_ALERTS, "{}");
    CHECK(test, unhalt_sys_said("do=put the key in place, then switch the channel on again"));
    unhalt_sys_on(test);
    unhalt_sys_tool(test, POSTING_TOOL_WAITING, "{}");
    CHECK(test, !unhalt_sys_said("the channel is stopped"));
}

static void unhalt_sys_stop_twice(ctest_t *test, uint16_t status, uint8_t outcome, uint8_t reason) {
    unhalt_sys_answer(test, status, outcome, unhalt_sys_revoked);
    CHECK_EQ_U64(test, unhalt_sys_open_alerts(reason), 1u);
    unhalt_sys_on(test);
    CHECK_EQ_U64(test, unhalt_sys_open_alerts(reason), 0u);
    CHECK_EQ_I64(test, e2e_tick_channels(&unhalt_sys_bench, 1u), EVSTEP_DONE);
    unhalt_sys_answer(test, status, outcome, unhalt_sys_revoked);
    CHECK_EQ_U64(test, unhalt_sys_open_alerts(reason), 1u);
    CHECK_EQ_U64(test, e2e_area_count_kind(&unhalt_sys_bench, CHANNELS_ALERT), 2u);
    CHECK_EQ_I64(test, e2e_tick_channels(&unhalt_sys_bench, 600u), EVSTEP_DONE);
    CHECK_EQ_U64(test, e2e_area_count_kind(&unhalt_sys_bench, CHANNELS_ALERT), 2u);
    CHECK(test, posting_bench_restart(&unhalt_sys_bench));
    CHECK_EQ_U64(test, unhalt_sys_open_alerts(reason), 1u);
}

static void t_unhalt_sys_key_removed_after_a_live_post_is_alerted(ctest_t *test) {
    unhalt_sys_open(test);
    unhalt_sys_due(test, 43u, "The first evening");
    unhalt_sys_answer(test, 200u, 0u, unhalt_sys_live);
    CHECK_EQ_U64(test, unhalt_sys_open_alerts(CHANNELS_ALERT_NOT_CONFIGURED), 0u);
    unhalt_sys_due(test, 44u, "The second evening");
    unhalt_sys_stop_twice(test, 0u, UNHALT_SYS_DRIVER_NO_SECRET, CHANNELS_ALERT_NOT_CONFIGURED);
    CHECK_EQ_U64(test, unhalt_sys_state(43u, 1u), EDITORIAL_PUB_LIVE_STATE);
    CHECK_EQ_U64(test, unhalt_sys_state(44u, 1u), EDITORIAL_PUB_IN_FLIGHT_STATE);
}

static void t_unhalt_sys_revoked_key_waits_and_is_alerted(ctest_t *test) {
    unhalt_sys_open(test);
    unhalt_sys_due(test, 45u, "An invented evening");
    unhalt_sys_stop_twice(test, 401u, 0u, CHANNELS_ALERT_AUTH_EXPIRED);
    CHECK_EQ_U64(test, unhalt_sys_state(45u, 1u), EDITORIAL_PUB_IN_FLIGHT_STATE);
    unhalt_sys_on(test);
    CHECK_EQ_I64(test, e2e_tick_channels(&unhalt_sys_bench, 1u), EVSTEP_DONE);
    unhalt_sys_answer(test, 200u, 0u, unhalt_sys_live);
    CHECK_EQ_U64(test, unhalt_sys_state(45u, 1u), EDITORIAL_PUB_LIVE_STATE);
    CHECK_EQ_U64(test, unhalt_sys_open_alerts(CHANNELS_ALERT_AUTH_EXPIRED), 0u);
}

static void unhalt_sys_withdraw(ctest_t *test, uint32_t num) {
    posting_bench_call call = {.num = num, .rev = 1u, .person = 9u, .actor = 2u, .text = ""};
    CHECK_EQ_I64(test, posting_bench_withdraw(&unhalt_sys_bench, &call), EVSTEP_DONE);
}

static void unhalt_sys_withdraw_with_on(ctest_t *test, bool withdraw_first) {
    unhalt_sys_open(test);
    unhalt_sys_due(test, 46u, "An invented evening");
    unhalt_sys_no_key(test);
    if (withdraw_first) unhalt_sys_withdraw(test, 46u);
    unhalt_sys_on(test);
    if (!withdraw_first) unhalt_sys_withdraw(test, 46u);
    CHECK_EQ_I64(test, e2e_tick_channels(&unhalt_sys_bench, 1u), EVSTEP_DONE);
    e2e_drain_editorial(&unhalt_sys_bench, 3u);
    CHECK_EQ_I64(test, e2e_tick_channels(&unhalt_sys_bench, 600u), EVSTEP_DONE);
    CHECK_EQ_U64(test, unhalt_sys_requests(), 1u);
    CHECK_EQ_U64(test, chan_sync_waiting(posting_bench_sync(&unhalt_sys_bench), UNHALT_SYS_CHANNEL).total, 0u);
    CHECK_EQ_U64(test, unhalt_sys_state(46u, 1u), EDITORIAL_PUB_FAILED_STATE);
}

static void t_unhalt_sys_withdrawn_post_never_leaves(ctest_t *test) {
    unhalt_sys_withdraw_with_on(test, true);
    unhalt_sys_withdraw_with_on(test, false);
}

static void t_unhalt_sys_words_of_a_withdrawn_post(ctest_t *test) {
    unhalt_sys_open(test);
    unhalt_sys_due(test, 49u, "An invented evening");
    unhalt_sys_no_key(test);
    unhalt_sys_withdraw(test, 49u);
    unhalt_sys_show(test, 49u);
    CHECK(test, unhalt_sys_said("never sent, the post was withdrawn or changed"));
    CHECK(test, !unhalt_sys_said("waiting, the channel is stopped"));
    unhalt_sys_tool(test, POSTING_TOOL_WAITING, "{}");
    CHECK(test, unhalt_sys_said("waiting: 0"));
    unhalt_sys_on(test);
    CHECK_EQ_I64(test, e2e_tick_channels(&unhalt_sys_bench, 600u), EVSTEP_DONE);
    CHECK_EQ_U64(test, unhalt_sys_requests(), 1u);
}

static void t_unhalt_sys_rescheduled_post_leaves_once(ctest_t *test) {
    posting_bench_call call = {.num = 47u, .rev = 2u, .person = 9u, .actor = 2u, .text = "The corrected evening"};
    unhalt_sys_open(test);
    unhalt_sys_due(test, 47u, "The first wording");
    unhalt_sys_no_key(test);
    unhalt_sys_withdraw(test, 47u);
    CHECK_EQ_I64(test, posting_bench_edit(&unhalt_sys_bench, &call), EVSTEP_DONE);
    CHECK_EQ_I64(test, posting_bench_approve(&unhalt_sys_bench, &call), EVSTEP_DONE);
    call.due_utc = POSTING_BENCH_START_UTC + (int64_t)unhalt_sys_bench.tick_at_s + 60;
    CHECK_EQ_I64(test, posting_bench_schedule_post(&unhalt_sys_bench, &call), EVSTEP_DONE);
    unhalt_sys_on(test);
    CHECK_EQ_I64(test, e2e_tick_kind(&unhalt_sys_bench, EDITORIAL_CLOCK_TICK, 90u), EVSTEP_DONE);
    for (uint32_t tick = 0; tick < 4u; tick++) {
        CHECK_EQ_I64(test, e2e_tick_channels(&unhalt_sys_bench, 1u), EVSTEP_DONE);
    }
    CHECK_EQ_U64(test, unhalt_sys_requests(), 2u);
    CHECK(test, e2e_area_has_request_text(&unhalt_sys_bench, "The corrected evening"));
    unhalt_sys_answer(test, 200u, 0u, unhalt_sys_live);
    CHECK_EQ_I64(test, e2e_tick_channels(&unhalt_sys_bench, 600u), EVSTEP_DONE);
    CHECK_EQ_U64(test, unhalt_sys_requests(), 2u);
    CHECK_EQ_U64(test, unhalt_sys_state(47u, 1u), EDITORIAL_PUB_FAILED_STATE);
    CHECK_EQ_U64(test, unhalt_sys_state(47u, 2u), EDITORIAL_PUB_LIVE_STATE);
}

static void unhalt_sys_answer_with_next_waiting(ctest_t *test, uint16_t status, const char *body) {
    e2e_answer_spec answer = {.status = status, .exchanged = 1u, .body = body};
    posting_bench_call call = {.num = 50u, .rev = 2u, .person = 9u, .actor = 2u, .text = "The corrected evening"};
    unhalt_sys_open(test);
    unhalt_sys_due(test, 50u, "The first wording");
    unhalt_sys_withdraw(test, 50u);
    CHECK_EQ_I64(test, posting_bench_edit(&unhalt_sys_bench, &call), EVSTEP_DONE);
    CHECK_EQ_I64(test, posting_bench_approve(&unhalt_sys_bench, &call), EVSTEP_DONE);
    call.due_utc = POSTING_BENCH_START_UTC + (int64_t)unhalt_sys_bench.tick_at_s + 60;
    CHECK_EQ_I64(test, posting_bench_schedule_post(&unhalt_sys_bench, &call), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_tick_kind(&unhalt_sys_bench, EDITORIAL_CLOCK_TICK, 90u), EVSTEP_DONE);
    CHECK_EQ_U64(test, unhalt_sys_state(50u, 2u), 0);
    CHECK_EQ_I64(test, e2e_answer_latest_go(&unhalt_sys_bench, &answer), EVSTEP_DONE);
    CHECK_EQ_U64(test, unhalt_sys_state(50u, 1u), EDITORIAL_PUB_IN_FLIGHT_STATE);
    CHECK_EQ_I64(test, e2e_tick_channels(&unhalt_sys_bench, 1u), EVSTEP_DONE);
    CHECK(test, !e2e_area_has_request_text(&unhalt_sys_bench, "The corrected evening"));
    e2e_drain_editorial(&unhalt_sys_bench, 3u);
    CHECK_EQ_I64(test, e2e_tick_channels(&unhalt_sys_bench, 600u), EVSTEP_DONE);
    e2e_drain_editorial(&unhalt_sys_bench, 3u);
    CHECK_EQ_U64(test, unhalt_sys_state(50u, 2u), 0);
}

static void t_unhalt_sys_nothing_leaves_before_an_answer_is_told(ctest_t *test) {
    unhalt_sys_answer_with_next_waiting(test, 502u, "{\"bad\":true}");
    CHECK_EQ_U64(test, unhalt_sys_requests(), 1u);
    CHECK_EQ_U64(test, unhalt_sys_state(50u, 1u), EDITORIAL_PUB_WAITS_PERSON_STATE);
    unhalt_sys_show(test, 50u);
    CHECK(test, unhalt_sys_said("Settle that first: call resolve with pub_id="));
    unhalt_sys_answer_with_next_waiting(test, 200u, unhalt_sys_live);
    CHECK_EQ_U64(test, unhalt_sys_requests(), 2u);
    CHECK_EQ_U64(test, unhalt_sys_state(50u, 1u), EDITORIAL_PUB_LIVE_STATE);
    CHECK(test, e2e_area_has_request_text(&unhalt_sys_bench, "deleteMessage"));
    CHECK(test, !e2e_area_has_request_text(&unhalt_sys_bench, "editMessageText"));
    CHECK(test, !e2e_area_has_request_text(&unhalt_sys_bench, "The corrected evening"));
}

static void t_unhalt_sys_restart_keeps_the_stop(ctest_t *test) {
    static chan_sync_book before;
    unhalt_sys_open_rows(test, true);
    unhalt_sys_start_s = UNHALT_SYS_LATER_START_S;
    unhalt_sys_due(test, 48u, "An invented evening");
    unhalt_sys_no_key(test);
    before = *posting_bench_sync(&unhalt_sys_bench);
    CHECK(test, posting_bench_restart(&unhalt_sys_bench));
    CHECK_EQ_MEM(test, posting_bench_sync(&unhalt_sys_bench), sizeof before, &before, sizeof before);
    CHECK_EQ_I64(test, e2e_tick_channels(&unhalt_sys_bench, 18000u), EVSTEP_DONE);
    CHECK_EQ_U64(test, unhalt_sys_requests(), 1u);
    unhalt_sys_on(test);
    before = *posting_bench_sync(&unhalt_sys_bench);
    CHECK(test, posting_bench_restart(&unhalt_sys_bench));
    CHECK_EQ_MEM(test, posting_bench_sync(&unhalt_sys_bench), sizeof before, &before, sizeof before);
    CHECK_EQ_I64(test, e2e_tick_channels(&unhalt_sys_bench, 1u), EVSTEP_DONE);
    CHECK_EQ_U64(test, unhalt_sys_requests(), 2u);
}

CTEST_SUITE("posting_unhalt_system",
            {"nothing_leaves_before_an_answer_is_told", t_unhalt_sys_nothing_leaves_before_an_answer_is_told},
            {"waiting_post_leaves_after_on", t_unhalt_sys_waiting_post_leaves_after_on},
            {"words_of_a_stopped_post", t_unhalt_sys_words_of_a_stopped_post},
            {"key_removed_after_a_live_post_is_alerted", t_unhalt_sys_key_removed_after_a_live_post_is_alerted},
            {"revoked_key_waits_and_is_alerted", t_unhalt_sys_revoked_key_waits_and_is_alerted},
            {"words_of_a_withdrawn_post", t_unhalt_sys_words_of_a_withdrawn_post},
            {"withdrawn_post_never_leaves", t_unhalt_sys_withdrawn_post_never_leaves},
            {"rescheduled_post_leaves_once", t_unhalt_sys_rescheduled_post_leaves_once},
            {"restart_keeps_the_stop", t_unhalt_sys_restart_keeps_the_stop})
