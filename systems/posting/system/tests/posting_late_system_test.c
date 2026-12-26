#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "systems/posting/editorial/pub_follow/pub_follow.h"
#include "systems/posting/foreign/posting_foreign.h"
#include "systems/posting/system/tests/posting_e2e_helpers.h"

enum { LATE_SYS_READER = 10, LATE_SYS_BURST = 100, LATE_SYS_FEED = 4, LATE_SYS_EVENTS = 40, LATE_SYS_START_S = 100000 };

static const char late_sys_ok[] =
    "{\"ok\":true,\"result\":{\"message_id\":42,\"chat\":{\"id\":-1009998887776,\"type\":\"channel\"}}}";
static const char late_sys_id[] = "{\"id\":\"100000000001_901\"}";
static const char late_sys_forbidden[] = "{\"ok\":false,\"error_code\":403,\"description\":\"Forbidden\"}";
static posting_bench late_sys_bench;
static unsigned char late_sys_buf[1024];
static uint64_t late_sys_answered[8];
static uint32_t late_sys_start_s;

static void late_sys_channel(ctest_t *test, uint8_t channel, uint8_t service) {
    e2e_chan_spec chan = {.channel = channel, .mode = 1u, .outcome_class = 2u, .service = service, .flags = 3u};
    const char *place = service == LATE_SYS_FEED ? "100000000001" : "-1009998887776";
    CHECK_EQ_I64(test, e2e_set_channel(&late_sys_bench, &chan), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_set_route_id(&late_sys_bench, channel, service == LATE_SYS_FEED ? 2u : 1u, place), EVSTEP_DONE);
}

static void late_sys_open(ctest_t *test) {
    ev_started started = {.starts = 1u};
    editorial_posting_editor_set reader = {.person = LATE_SYS_READER, .role = 1u};
    memset(late_sys_answered, 0, sizeof late_sys_answered);
    late_sys_start_s = 0u;
    CHECK(test, e2e_open(&late_sys_bench));
    CHECK_EQ_I64(test, posting_bench_step(&late_sys_bench, EV_KIND_STARTED, &started, sizeof started), EVSTEP_DONE);
    late_sys_channel(test, 1u, 1u);
    CHECK_EQ_I64(test, posting_bench_step(&late_sys_bench, EDITORIAL_POSTING_EDITOR_SET, &reader, sizeof reader),
                 EVSTEP_DONE);
}

static void late_sys_switch(ctest_t *test, uint8_t channel, uint8_t enabled) {
    CHECK_EQ_I64(test, e2e_set_switch(&late_sys_bench, channel, enabled), EVSTEP_DONE);
}

static void late_sys_due(ctest_t *test, uint32_t num, uint8_t channel) {
    char text[48];
    e2e_post_spec post = {.num = num, .channel = channel, .mode = 1u, .text = text,
                          .event_num = 1u + (num - 1u) % LATE_SYS_EVENTS, .event_after_s = late_sys_start_s};
    (void)snprintf(text, sizeof text, "An invented evening %u.", num);
    post.due_utc = POSTING_BENCH_START_UTC + (int64_t)late_sys_bench.tick_at_s + 50;
    CHECK_EQ_I64(test, e2e_schedule_to_due(&late_sys_bench, &post), EVSTEP_DONE);
}

static uint8_t late_sys_state(uint32_t num, uint32_t revision, uint8_t channel) {
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    const publications_record *record;
    e2e_pub_id_of(num, revision, channel, pub_id);
    record = publications_by_id(posting_bench_pubs(&late_sys_bench), pub_id);
    return record == NULL ? 0u : record->state;
}

static uint32_t late_sys_in_state(uint32_t first, uint32_t count, uint8_t channel, uint8_t state) {
    uint32_t found = 0;
    for (uint32_t num = first; num < first + count; num++) {
        if (late_sys_state(num, 1u, channel) == state) found++;
    }
    return found;
}

static bool late_sys_held(const publications_record *record) {
    const chan_sync_book *book = posting_bench_sync(&late_sys_bench);
    if (chan_sync_find_by_pub(book, record->pub_id) < CHAN_SYNC_QUEUE_CAP) return true;
    if (record->offer == PUBLICATIONS_OFFER_AGAIN && posting_bench_pubs(&late_sys_bench)->offers != 0u) return true;
    return (book->channels[record->channel - 1u].no_room & CHAN_NO_ROOM_SEND) != 0;
}

static uint32_t late_sys_lost(void) {
    const publications_book *book = posting_bench_pubs(&late_sys_bench);
    uint32_t lost = 0;
    for (uint32_t slot = 0; slot < PUBLICATIONS_CAP; slot++) {
        const publications_record *record = &book->records[slot];
        if (record->state != EDITORIAL_PUB_DUE_STATE || record->offer == PUBLICATIONS_OFFER_TAKEN) continue;
        if (!late_sys_held(record)) lost++;
    }
    return lost;
}

static uint32_t late_sys_requests(void) {
    return e2e_area_count_kind(&late_sys_bench, CHANNELS_OUTCALL_REQUEST);
}

static void late_sys_answer(ctest_t *test, uint8_t service, uint16_t status, const char *body) {
    outcall_answered answer = {.status = status, .exchanged = 1u};
    uint64_t go_seq = e2e_latest_go_seq(&late_sys_bench, service);
    uint32_t length = 0;
    if (go_seq == 0 || go_seq == late_sys_answered[service]) return;
    late_sys_answered[service] = go_seq;
    while (body[length] != '\0') length++;
    answer.go_seq = go_seq;
    answer.body_bytes = length;
    memcpy(late_sys_buf, &answer, sizeof answer);
    memcpy(late_sys_buf + sizeof answer, body, length);
    CHECK_EQ_I64(test, posting_bench_step(&late_sys_bench, CHANNELS_OUTCALL_ANSWERED, late_sys_buf,
                                          (uint32_t)sizeof answer + length), EVSTEP_DONE);
}

static void late_sys_run(ctest_t *test, uint32_t seconds) {
    for (uint32_t second = 0; second < seconds; second++) {
        CHECK_EQ_I64(test, e2e_tick_kind(&late_sys_bench, CHANNELS_CLOCK_TICK, 1u), EVSTEP_DONE);
        late_sys_answer(test, 1u, 200u, late_sys_ok);
        late_sys_answer(test, LATE_SYS_FEED, 200u, late_sys_id);
        for (uint32_t tick = 0; tick < 4u; tick++) {
            CHECK_EQ_I64(test, e2e_tick_kind(&late_sys_bench, EDITORIAL_CLOCK_TICK, 0u), EVSTEP_DONE);
        }
        CHECK_EQ_U64(test, late_sys_lost(), 0u);
    }
}

static void late_sys_withdraw(ctest_t *test, uint32_t num) {
    posting_bench_call call = {.num = num, .rev = 1u, .person = 9u, .actor = 2u, .text = ""};
    CHECK_EQ_I64(test, posting_bench_withdraw(&late_sys_bench, &call), EVSTEP_DONE);
}

static void late_sys_tool(ctest_t *test, uint16_t tool, const char *args) {
    call_request request = {.starts = 1u, .address = {.system = 1u, .slot = EDITORIAL_SCOPE}};
    uint32_t length = 0;
    while (args[length] != '\0') length++;
    request.ticket = (call_ticket){.conn = 9000u, .person = LATE_SYS_READER, .tool = tool, .caller = 1u};
    request.args_bytes = length;
    memcpy(late_sys_buf, &request, sizeof request);
    memcpy(late_sys_buf + sizeof request, args, length);
    CHECK_EQ_I64(test, posting_bench_routed(&late_sys_bench, POSTING_FOREIGN_CALL_REQUEST_7, late_sys_buf,
                                            (uint32_t)sizeof request + length), EVSTEP_DONE);
}

static bool late_sys_said(const char *needle) {
    size_t length = strlen(needle);
    for (uint32_t index = 0; index < late_sys_bench.record_count; index++) {
        const posting_bench_record *record = &late_sys_bench.records[index];
        if (record->head.kind != EDITORIAL_CALL_REPLY) continue;
        for (size_t pos = CALL_REPLY_BYTES; pos + length <= record->head.len; pos++) {
            if (memcmp(record->payload + pos, needle, length) == 0) return true;
        }
    }
    return false;
}

static void late_sys_show(ctest_t *test, uint32_t num) {
    char args[80];
    (void)snprintf(args, sizeof args, "{\"post_id\":\"100000000000000000000000%08x\"}", num);
    late_sys_tool(test, POSTING_TOOL_SHOW, args);
}

static void t_late_sys_a_burst_of_100_posts_loses_none(ctest_t *test) {
    late_sys_open(test);
    late_sys_start_s = LATE_SYS_START_S;
    for (uint32_t num = 1; num <= LATE_SYS_BURST; num++) late_sys_due(test, num, 1u);
    CHECK_EQ_U64(test, chan_sync_waiting(posting_bench_sync(&late_sys_bench), 1u).total, 48u);
    CHECK_EQ_U64(test, late_sys_in_state(1u, LATE_SYS_BURST, 1u, EDITORIAL_PUB_DUE_STATE), LATE_SYS_BURST);
    CHECK_EQ_U64(test, late_sys_lost(), 0u);
    late_sys_switch(test, 1u, 1u);
    late_sys_run(test, 60u);
    CHECK(test, posting_bench_restart(&late_sys_bench));
    CHECK_EQ_U64(test, late_sys_lost(), 0u);
    late_sys_run(test, 200u);
    CHECK_EQ_U64(test, late_sys_in_state(1u, LATE_SYS_BURST, 1u, EDITORIAL_PUB_LIVE_STATE), LATE_SYS_BURST);
    CHECK_EQ_U64(test, late_sys_requests(), LATE_SYS_BURST);
}

static void t_late_sys_two_bursts_on_two_channels_lose_none(ctest_t *test) {
    late_sys_open(test);
    late_sys_start_s = LATE_SYS_START_S;
    late_sys_channel(test, 2u, LATE_SYS_FEED);
    for (uint32_t num = 1; num <= 40u; num++) {
        late_sys_due(test, num, 1u);
        late_sys_due(test, 200u + num, 2u);
    }
    late_sys_switch(test, 1u, 1u);
    late_sys_run(test, 5u);
    late_sys_switch(test, 2u, 1u);
    late_sys_run(test, 20u);
    for (uint32_t num = 41; num <= 60u; num++) late_sys_due(test, num, 1u);
    late_sys_run(test, 300u);
    CHECK_EQ_U64(test, late_sys_in_state(1u, 60u, 1u, EDITORIAL_PUB_LIVE_STATE), 60u);
    CHECK_EQ_U64(test, late_sys_in_state(201u, 40u, 2u, EDITORIAL_PUB_LIVE_STATE), 40u);
    CHECK_EQ_U64(test, late_sys_requests(), 100u);
}

static uint32_t late_sys_follows(uint8_t status) {
    uint32_t bytes = 0;
    uint32_t found = 0;
    uint16_t sel = evplan_selector_named(&late_sys_bench.plan, 0, "editorial.pub_follow");
    const pub_follow_state *follow = evplan_state(&late_sys_bench.plan, 0, sel, &bytes);
    for (uint32_t slot = 0; slot < PUB_FOLLOW_ACTION_CAP; slot++) {
        if (follow->actions[slot].status == status) found++;
    }
    return found;
}

static void t_late_sys_40_deletes_at_once_all_go(ctest_t *test) {
    late_sys_open(test);
    late_sys_switch(test, 1u, 1u);
    for (uint32_t num = 1; num <= 40u; num++) {
        late_sys_due(test, num, 1u);
        late_sys_run(test, 3u);
    }
    CHECK_EQ_U64(test, late_sys_requests(), 40u);
    for (uint32_t num = 1; num <= 40u; num++) late_sys_withdraw(test, num);
    CHECK_EQ_U64(test, late_sys_follows(PUB_FOLLOW_STATUS_PENDING), 40u);
    CHECK_EQ_U64(test, chan_sync_waiting(posting_bench_sync(&late_sys_bench), 1u).total, 15u);
    late_sys_run(test, 300u);
    CHECK_EQ_U64(test, late_sys_follows(PUB_FOLLOW_STATUS_PENDING), 0u);
    CHECK_EQ_U64(test, late_sys_requests(), 80u);
}

static void t_late_sys_a_late_post_is_told_and_goes_again_when_changed(ctest_t *test) {
    posting_bench_call call = {.num = 7u, .rev = 1u, .person = 9u, .actor = 1u, .reason = 1u, .text = "A later evening"};
    late_sys_open(test);
    late_sys_due(test, 7u, 1u);
    CHECK_EQ_I64(test, e2e_tick_kind(&late_sys_bench, EDITORIAL_CLOCK_TICK, 21700u), EVSTEP_DONE);
    late_sys_switch(test, 1u, 1u);
    late_sys_run(test, 5u);
    CHECK_EQ_U64(test, late_sys_requests(), 0u);
    CHECK_EQ_U64(test, late_sys_state(7u, 1u, 1u), EDITORIAL_PUB_FAILED_STATE);
    late_sys_show(test, 7u);
    CHECK(test, late_sys_said("state=failed, its time passed too long ago"));
    CHECK(test, late_sys_said("not sent: its time passed too long ago\n"));
    CHECK(test, !late_sys_said("not sent: not sent"));
    CHECK(test, !late_sys_said("to send it, schedule it again"));
    CHECK_EQ_I64(test, posting_bench_stale(&late_sys_bench, &call), EVSTEP_DONE);
    call.rev = 2u;
    CHECK_EQ_I64(test, posting_bench_edit(&late_sys_bench, &call), EVSTEP_DONE);
    call.actor = 2u;
    CHECK_EQ_I64(test, posting_bench_approve(&late_sys_bench, &call), EVSTEP_DONE);
    call.due_utc = POSTING_BENCH_START_UTC + (int64_t)late_sys_bench.tick_at_s + 60;
    CHECK_EQ_I64(test, posting_bench_schedule_post(&late_sys_bench, &call), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_tick_kind(&late_sys_bench, EDITORIAL_CLOCK_TICK, 90u), EVSTEP_DONE);
    late_sys_run(test, 5u);
    CHECK_EQ_U64(test, late_sys_requests(), 1u);
    CHECK_EQ_U64(test, late_sys_state(7u, 2u, 1u), EDITORIAL_PUB_LIVE_STATE);
}

static void t_late_sys_a_cancelled_post_comes_down_days_later(ctest_t *test) {
    late_sys_open(test);
    late_sys_switch(test, 1u, 1u);
    late_sys_due(test, 8u, 1u);
    late_sys_run(test, 3u);
    late_sys_switch(test, 1u, 0u);
    late_sys_withdraw(test, 8u);
    CHECK_EQ_I64(test, e2e_tick_kind(&late_sys_bench, EDITORIAL_CLOCK_TICK, 700000u), EVSTEP_DONE);
    CHECK_EQ_U64(test, late_sys_requests(), 1u);
    late_sys_switch(test, 1u, 1u);
    late_sys_run(test, 3u);
    CHECK_EQ_U64(test, late_sys_requests(), 2u);
    CHECK_EQ_U64(test, late_sys_follows(PUB_FOLLOW_STATUS_PENDING), 0u);
}

static void t_late_sys_a_refused_post_is_named_with_the_way_out(ctest_t *test) {
    late_sys_open(test);
    late_sys_switch(test, 1u, 1u);
    late_sys_due(test, 9u, 1u);
    late_sys_due(test, 10u, 1u);
    CHECK_EQ_I64(test, e2e_tick_channels(&late_sys_bench, 1u), EVSTEP_DONE);
    late_sys_answer(test, 1u, 403u, late_sys_forbidden);
    e2e_drain_editorial(&late_sys_bench, 3u);
    late_sys_tool(test, POSTING_TOOL_ALERTS, "{}");
    CHECK(test, late_sys_said(" post_id=10000000000000000000000000000009"));
    CHECK(test, late_sys_said("if it stops on this post again, withdraw it, or change it"));
    late_sys_withdraw(test, 9u);
    late_sys_switch(test, 1u, 1u);
    late_sys_run(test, 5u);
    CHECK_EQ_U64(test, late_sys_requests(), 2u);
    CHECK_EQ_U64(test, late_sys_state(10u, 1u, 1u), EDITORIAL_PUB_LIVE_STATE);
}

CTEST_SUITE("posting_late_system",
            {"a_burst_of_100_posts_loses_none", t_late_sys_a_burst_of_100_posts_loses_none},
            {"two_bursts_on_two_channels_lose_none", t_late_sys_two_bursts_on_two_channels_lose_none},
            {"40_deletes_at_once_all_go", t_late_sys_40_deletes_at_once_all_go},
            {"a_late_post_is_told_and_goes_again_when_changed", t_late_sys_a_late_post_is_told_and_goes_again_when_changed},
            {"a_cancelled_post_comes_down_days_later", t_late_sys_a_cancelled_post_comes_down_days_later},
            {"a_refused_post_is_named_with_the_way_out", t_late_sys_a_refused_post_is_named_with_the_way_out})
