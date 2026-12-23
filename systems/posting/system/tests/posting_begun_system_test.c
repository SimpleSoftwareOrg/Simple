#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "systems/posting/foreign/posting_foreign.h"
#include "systems/posting/system/tests/posting_e2e_helpers.h"

enum { BEGUN_SYS_READER = 10, BEGUN_SYS_START_S = 7200, BEGUN_SYS_BEFORE_S = 7000, BEGUN_SYS_AFTER_S = 7300, BEGUN_SYS_NUM = 7 };

static const char begun_sys_ok[] =
    "{\"ok\":true,\"result\":{\"message_id\":42,\"chat\":{\"id\":-1009998887776,\"type\":\"channel\"}}}";
static posting_bench begun_sys_bench;
static unsigned char begun_sys_buf[1024];
static uint64_t begun_sys_answered;

static void begun_sys_open(ctest_t *test, uint8_t enabled) {
    ev_started started = {.starts = 1u};
    editorial_posting_editor_set reader = {.person = BEGUN_SYS_READER, .role = 1u};
    e2e_chan_spec chan = {.channel = 1u, .mode = 1u, .outcome_class = 2u, .service = 1u, .flags = 3u};
    begun_sys_answered = 0u;
    CHECK(test, e2e_open(&begun_sys_bench));
    CHECK_EQ_I64(test, posting_bench_step(&begun_sys_bench, EV_KIND_STARTED, &started, sizeof started), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_set_channel(&begun_sys_bench, &chan), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_set_route_id(&begun_sys_bench, 1u, 1u, "-1009998887776"), EVSTEP_DONE);
    CHECK_EQ_I64(test, posting_bench_step(&begun_sys_bench, EDITORIAL_POSTING_EDITOR_SET, &reader, sizeof reader),
                 EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_set_switch(&begun_sys_bench, 1u, enabled), EVSTEP_DONE);
}

static void begun_sys_plan(ctest_t *test, uint32_t after_s) {
    posting_bench_call call = {.num = BEGUN_SYS_NUM, .rev = 1u, .person = 9u, .actor = 2u,
                               .due_utc = POSTING_BENCH_START_UTC + (int64_t)begun_sys_bench.tick_at_s + after_s};
    CHECK_EQ_I64(test, posting_bench_schedule_post(&begun_sys_bench, &call), EVSTEP_DONE);
}

static void begun_sys_post(ctest_t *test, uint32_t after_s) {
    e2e_post_spec post = {.num = BEGUN_SYS_NUM, .channel = 1u, .mode = 1u, .text = "An invented evening.", .event_num = 1u};
    posting_bench_call call = {.num = BEGUN_SYS_NUM, .rev = 1u, .person = 9u, .actor = 2u,
                               .text = "An invented evening."};
    CHECK_EQ_I64(test, e2e_send_draft(&begun_sys_bench, &post), EVSTEP_DONE);
    CHECK_EQ_I64(test, posting_bench_approve(&begun_sys_bench, &call), EVSTEP_DONE);
    begun_sys_plan(test, after_s);
}

static uint32_t begun_sys_requests(void) {
    return e2e_area_count_kind(&begun_sys_bench, CHANNELS_OUTCALL_REQUEST);
}

static void begun_sys_answer(ctest_t *test) {
    outcall_answered answer = {.status = 200u, .exchanged = 1u, .body_bytes = sizeof begun_sys_ok - 1u};
    answer.go_seq = e2e_latest_go_seq(&begun_sys_bench, 1u);
    if (answer.go_seq == 0u || answer.go_seq == begun_sys_answered) return;
    begun_sys_answered = answer.go_seq;
    memcpy(begun_sys_buf, &answer, sizeof answer);
    memcpy(begun_sys_buf + sizeof answer, begun_sys_ok, answer.body_bytes);
    CHECK_EQ_I64(test, posting_bench_step(&begun_sys_bench, CHANNELS_OUTCALL_ANSWERED, begun_sys_buf,
                                          (uint32_t)sizeof answer + answer.body_bytes), EVSTEP_DONE);
}

static void begun_sys_run(ctest_t *test, uint32_t seconds) {
    for (uint32_t second = 0; second < seconds; second++) {
        CHECK_EQ_I64(test, e2e_tick_kind(&begun_sys_bench, EDITORIAL_CLOCK_TICK, 1u), EVSTEP_DONE);
        CHECK_EQ_I64(test, e2e_tick_kind(&begun_sys_bench, CHANNELS_CLOCK_TICK, 0u), EVSTEP_DONE);
        begun_sys_answer(test);
    }
}

static uint32_t begun_sys_starts(void) {
    uint32_t count = e2e_area_count_kind(&begun_sys_bench, EV_KIND_STARTED);
    return count == 1u ? 1u : count + 1u;
}

static bool begun_sys_said(ctest_t *test, uint16_t tool, const char *needle) {
    call_request request = {.starts = begun_sys_starts(), .address = {.system = 1u, .slot = EDITORIAL_SCOPE}};
    const posting_bench_record *record;
    const char *args = tool == POSTING_TOOL_SHOW ? "{\"post_id\":\"10000000000000000000000000000007\"}" : "{}";
    size_t length = strlen(needle);
    request.ticket = (call_ticket){.conn = 9000u, .person = BEGUN_SYS_READER, .tool = tool, .caller = 1u};
    request.args_bytes = (uint32_t)strlen(args);
    memcpy(begun_sys_buf, &request, sizeof request);
    memcpy(begun_sys_buf + sizeof request, args, request.args_bytes);
    CHECK_EQ_I64(test, posting_bench_routed(&begun_sys_bench, POSTING_FOREIGN_CALL_REQUEST_7, begun_sys_buf,
                                            (uint32_t)sizeof request + request.args_bytes), EVSTEP_DONE);
    record = posting_bench_first_kind(&begun_sys_bench, EDITORIAL_CALL_REPLY);
    if (record == NULL) return false;
    for (size_t pos = CALL_REPLY_BYTES; pos + length <= record->head.len; pos++) {
        if (memcmp(record->payload + pos, needle, length) == 0) return true;
    }
    return false;
}

static void begun_sys_pass_the_start(ctest_t *test) {
    CHECK_EQ_I64(test, e2e_tick_kind(&begun_sys_bench, EDITORIAL_CLOCK_TICK, BEGUN_SYS_START_S + 10u), EVSTEP_DONE);
}

static void begun_sys_check_not_sent(ctest_t *test) {
    CHECK_EQ_U64(test, begun_sys_requests(), 0u);
    CHECK_EQ_U64(test, e2e_area_count_kind(&begun_sys_bench, EDITORIAL_POST_MISSED), 1u);
    CHECK(test, begun_sys_said(test, POSTING_TOOL_ALERTS, "alert kind=post_missed subject=10000000000000000000000000000007"));
    CHECK(test, begun_sys_said(test, POSTING_TOOL_ALERTS, "the event has already begun"));
    CHECK(test, begun_sys_said(test, POSTING_TOOL_SHOW, "the event has already begun"));
    CHECK(test, begun_sys_said(test, POSTING_TOOL_WAITING, "post 10000000000000000000000000000007 rev=1 ch=1 state=missed"));
}

static void t_begun_sys_a_delayed_post_is_not_sent_and_goes_after_a_new_time(ctest_t *test) {
    begun_sys_open(test, 0u);
    begun_sys_post(test, BEGUN_SYS_BEFORE_S);
    begun_sys_run(test, 2u);
    begun_sys_pass_the_start(test);
    CHECK_EQ_I64(test, e2e_set_switch(&begun_sys_bench, 1u, 1u), EVSTEP_DONE);
    begun_sys_run(test, 3u);
    begun_sys_check_not_sent(test);
    CHECK(test, posting_bench_restart(&begun_sys_bench));
    begun_sys_check_not_sent(test);
    begun_sys_plan(test, 5u);
    begun_sys_run(test, 10u);
    CHECK_EQ_U64(test, begun_sys_requests(), 1u);
    CHECK(test, begun_sys_said(test, POSTING_TOOL_ALERTS, "alerts: 0 "));
}

static void t_begun_sys_a_restart_over_the_start_does_not_send(ctest_t *test) {
    begun_sys_open(test, 1u);
    begun_sys_post(test, BEGUN_SYS_BEFORE_S);
    simclock_advance(&begun_sys_bench.clock, (uint64_t)(BEGUN_SYS_START_S + 10u) * 1000u);
    begun_sys_bench.tick_at_s += BEGUN_SYS_START_S + 10u;
    CHECK(test, posting_bench_restart(&begun_sys_bench));
    begun_sys_run(test, 3u);
    begun_sys_check_not_sent(test);
}

static void t_begun_sys_an_old_plan_after_the_start_is_kept(ctest_t *test) {
    begun_sys_open(test, 1u);
    begun_sys_post(test, BEGUN_SYS_AFTER_S);
    CHECK_EQ_I64(test, e2e_tick_kind(&begun_sys_bench, EDITORIAL_CLOCK_TICK, BEGUN_SYS_AFTER_S + 1u), EVSTEP_DONE);
    begun_sys_run(test, 3u);
    CHECK_EQ_U64(test, begun_sys_requests(), 1u);
}

static void t_begun_sys_an_old_plan_after_the_start_goes_after_a_delay(ctest_t *test) {
    begun_sys_open(test, 0u);
    begun_sys_post(test, BEGUN_SYS_AFTER_S);
    CHECK_EQ_I64(test, e2e_tick_kind(&begun_sys_bench, EDITORIAL_CLOCK_TICK, BEGUN_SYS_AFTER_S + 60u), EVSTEP_DONE);
    begun_sys_run(test, 2u);
    CHECK_EQ_I64(test, e2e_set_switch(&begun_sys_bench, 1u, 1u), EVSTEP_DONE);
    begun_sys_run(test, 3u);
    CHECK_EQ_U64(test, begun_sys_requests(), 1u);
}

static const char begun_sys_slow_down[] =
    "{\"ok\":false,\"error_code\":429,\"description\":\"Too Many Requests\",\"parameters\":{\"retry_after\":30}}";

static void begun_sys_answer_slow_down(ctest_t *test) {
    outcall_answered answer = {.status = 429u, .exchanged = 1u, .body_bytes = sizeof begun_sys_slow_down - 1u};
    answer.go_seq = e2e_latest_go_seq(&begun_sys_bench, 1u);
    CHECK(test, answer.go_seq != 0u);
    begun_sys_answered = answer.go_seq;
    memcpy(begun_sys_buf, &answer, sizeof answer);
    memcpy(begun_sys_buf + sizeof answer, begun_sys_slow_down, answer.body_bytes);
    CHECK_EQ_I64(test, posting_bench_step(&begun_sys_bench, CHANNELS_OUTCALL_ANSWERED, begun_sys_buf,
                                          (uint32_t)sizeof answer + answer.body_bytes), EVSTEP_DONE);
}

static void t_begun_sys_a_waiting_time_over_the_start_does_not_send(ctest_t *test) {
    begun_sys_open(test, 1u);
    begun_sys_post(test, 1u);
    for (uint32_t second = 0; second < 5u && begun_sys_requests() == 0u; second++) {
        CHECK_EQ_I64(test, e2e_tick_kind(&begun_sys_bench, EDITORIAL_CLOCK_TICK, 1u), EVSTEP_DONE);
        CHECK_EQ_I64(test, e2e_tick_kind(&begun_sys_bench, CHANNELS_CLOCK_TICK, 0u), EVSTEP_DONE);
    }
    CHECK_EQ_U64(test, begun_sys_requests(), 1u);
    begun_sys_answer_slow_down(test);
    CHECK_EQ_U64(test, e2e_area_count_kind(&begun_sys_bench, EDITORIAL_POST_MISSED), 0u);
    begun_sys_pass_the_start(test);
    CHECK_EQ_I64(test, e2e_tick_channels(&begun_sys_bench, 1u), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_tick_channels(&begun_sys_bench, 400u), EVSTEP_DONE);
    begun_sys_run(test, 5u);
    CHECK_EQ_U64(test, begun_sys_requests(), 1u);
    CHECK_EQ_U64(test, e2e_area_count_kind(&begun_sys_bench, EDITORIAL_POST_MISSED), 1u);
    CHECK(test, begun_sys_said(test, POSTING_TOOL_ALERTS, "the event has already begun"));
}

CTEST_SUITE("posting_begun_system",
            {"a_delayed_post_is_not_sent_and_goes_after_a_new_time", t_begun_sys_a_delayed_post_is_not_sent_and_goes_after_a_new_time},
            {"a_restart_over_the_start_does_not_send", t_begun_sys_a_restart_over_the_start_does_not_send},
            {"an_old_plan_after_the_start_is_kept", t_begun_sys_an_old_plan_after_the_start_is_kept},
            {"an_old_plan_after_the_start_goes_after_a_delay", t_begun_sys_an_old_plan_after_the_start_goes_after_a_delay},
            {"a_waiting_time_over_the_start_does_not_send", t_begun_sys_a_waiting_time_over_the_start_does_not_send})
