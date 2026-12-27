#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "systems/posting/foreign/posting_foreign.h"
#include "systems/posting/system/tests/posting_e2e_helpers.h"

enum { MISSED_SYS_READER = 10, MISSED_SYS_LIMIT_S = 21600, MISSED_SYS_NUM = 7, MISSED_SYS_EVENT_S = 172800 };

static const char missed_sys_ok[] =
    "{\"ok\":true,\"result\":{\"message_id\":42,\"chat\":{\"id\":-1009998887776,\"type\":\"channel\"}}}";
static posting_bench missed_sys_bench;
static unsigned char missed_sys_buf[1024];
static uint64_t missed_sys_answered;
static uint32_t missed_sys_event_s;

static void missed_sys_open(ctest_t *test, uint8_t enabled) {
    ev_started started = {.starts = 1u};
    editorial_posting_editor_set reader = {.person = MISSED_SYS_READER, .role = 1u};
    e2e_chan_spec chan = {.channel = 1u, .mode = 1u, .outcome_class = 2u, .service = 1u, .flags = 3u};
    missed_sys_answered = 0u;
    missed_sys_event_s = MISSED_SYS_EVENT_S;
    CHECK(test, e2e_open(&missed_sys_bench));
    CHECK_EQ_I64(test, posting_bench_step(&missed_sys_bench, EV_KIND_STARTED, &started, sizeof started), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_set_channel(&missed_sys_bench, &chan), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_set_route_id(&missed_sys_bench, 1u, 1u, "-1009998887776"), EVSTEP_DONE);
    CHECK_EQ_I64(test, posting_bench_step(&missed_sys_bench, EDITORIAL_POSTING_EDITOR_SET, &reader, sizeof reader),
                 EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_set_switch(&missed_sys_bench, 1u, enabled), EVSTEP_DONE);
}

static void missed_sys_plan(ctest_t *test, uint32_t after_s) {
    posting_bench_call call = {.num = MISSED_SYS_NUM, .rev = 1u, .person = 9u, .actor = 2u,
                               .due_utc = POSTING_BENCH_START_UTC + (int64_t)missed_sys_bench.tick_at_s + after_s};
    CHECK_EQ_I64(test, posting_bench_schedule_post(&missed_sys_bench, &call), EVSTEP_DONE);
}

static void missed_sys_post(ctest_t *test, uint32_t after_s) {
    e2e_post_spec post = {.num = MISSED_SYS_NUM, .channel = 1u, .mode = 1u, .text = "An invented evening.", .event_num = 1u,
                          .event_after_s = missed_sys_event_s};
    posting_bench_call call = {.num = MISSED_SYS_NUM, .rev = 1u, .person = 9u, .actor = 2u,
                               .text = "An invented evening."};
    CHECK_EQ_I64(test, e2e_send_draft(&missed_sys_bench, &post), EVSTEP_DONE);
    CHECK_EQ_I64(test, posting_bench_approve(&missed_sys_bench, &call), EVSTEP_DONE);
    missed_sys_plan(test, after_s);
}

static uint32_t missed_sys_requests(void) {
    return e2e_area_count_kind(&missed_sys_bench, CHANNELS_OUTCALL_REQUEST);
}

static void missed_sys_answer(ctest_t *test) {
    outcall_answered answer = {.status = 200u, .exchanged = 1u, .body_bytes = sizeof missed_sys_ok - 1u};
    answer.go_seq = e2e_latest_go_seq(&missed_sys_bench, 1u);
    if (answer.go_seq == 0u || answer.go_seq == missed_sys_answered) return;
    missed_sys_answered = answer.go_seq;
    memcpy(missed_sys_buf, &answer, sizeof answer);
    memcpy(missed_sys_buf + sizeof answer, missed_sys_ok, answer.body_bytes);
    CHECK_EQ_I64(test, posting_bench_step(&missed_sys_bench, CHANNELS_OUTCALL_ANSWERED, missed_sys_buf,
                                          (uint32_t)sizeof answer + answer.body_bytes), EVSTEP_DONE);
}

static void missed_sys_run(ctest_t *test, uint32_t seconds) {
    for (uint32_t second = 0; second < seconds; second++) {
        CHECK_EQ_I64(test, e2e_tick_kind(&missed_sys_bench, EDITORIAL_CLOCK_TICK, 1u), EVSTEP_DONE);
        CHECK_EQ_I64(test, e2e_tick_kind(&missed_sys_bench, CHANNELS_CLOCK_TICK, 0u), EVSTEP_DONE);
        missed_sys_answer(test);
    }
}

static uint32_t missed_sys_starts(void) {
    uint32_t count = e2e_area_count_kind(&missed_sys_bench, EV_KIND_STARTED);
    return count == 1u ? 1u : count + 1u;
}

static bool missed_sys_said(ctest_t *test, uint16_t tool, const char *needle) {
    call_request request = {.starts = missed_sys_starts(), .address = {.system = 1u, .slot = EDITORIAL_SCOPE}};
    const posting_bench_record *record;
    const char *args = tool == POSTING_TOOL_SHOW ? "{\"post_id\":\"10000000000000000000000000000007\"}" : "{}";
    size_t length = strlen(needle);
    request.ticket = (call_ticket){.conn = 9000u, .person = MISSED_SYS_READER, .tool = tool, .caller = 1u};
    request.args_bytes = (uint32_t)strlen(args);
    memcpy(missed_sys_buf, &request, sizeof request);
    memcpy(missed_sys_buf + sizeof request, args, request.args_bytes);
    CHECK_EQ_I64(test, posting_bench_routed(&missed_sys_bench, POSTING_FOREIGN_CALL_REQUEST_7, missed_sys_buf,
                                            (uint32_t)sizeof request + request.args_bytes), EVSTEP_DONE);
    record = posting_bench_first_kind(&missed_sys_bench, EDITORIAL_CALL_REPLY);
    if (record == NULL) return false;
    for (size_t pos = CALL_REPLY_BYTES; pos + length <= record->head.len; pos++) {
        if (memcmp(record->payload + pos, needle, length) == 0) return true;
    }
    return false;
}

static uint32_t missed_sys_counted(void) {
    const posting_content_state *content = posting_bench_content(&missed_sys_bench);
    uint32_t found = 0;
    for (uint32_t slot = 0; slot < POSTING_CONTENT_POSTS_CAP; slot++) {
        const posting_content_post *post = &content->posts[slot];
        if (post->state == EDITORIAL_POST_SCHEDULED_STATE && post->missed != 0) found++;
    }
    return found;
}

static const char missed_sys_advice[] =
    " action=schedule post_id=10000000000000000000000000000007 do=schedule it again with at=now or a new time, or withdraw it";

static void missed_sys_check_rows(ctest_t *test, const char *why) {
    CHECK(test, missed_sys_said(test, POSTING_TOOL_SHOW, "state: missed, planned for "));
    CHECK(test, missed_sys_said(test, POSTING_TOOL_SHOW, why));
    CHECK(test, missed_sys_said(test, POSTING_TOOL_WAITING, "waiting: 1\n"));
    CHECK(test, missed_sys_said(test, POSTING_TOOL_WAITING, "post 10000000000000000000000000000007 rev=1 ch=1 state=missed"));
    CHECK(test, missed_sys_said(test, POSTING_TOOL_WAITING_ALL, "posts_missed count=1 "));
    CHECK_EQ_U64(test, missed_sys_counted(), 1u);
}

static void missed_sys_check_told(ctest_t *test, const char *why) {
    CHECK(test, missed_sys_said(test, POSTING_TOOL_ALERTS, "alert kind=post_missed subject=10000000000000000000000000000007"));
    CHECK(test, missed_sys_said(test, POSTING_TOOL_ALERTS, why));
    CHECK(test, missed_sys_said(test, POSTING_TOOL_ALERTS, missed_sys_advice));
    missed_sys_check_rows(test, why);
}

static void missed_sys_check_not_sent(ctest_t *test) {
    CHECK(test, missed_sys_said(test, POSTING_TOOL_ALERTS,
                                "alerts: 1 dropped=0\nalert kind=posts_not_sent channel=1 severity=info count=1 reason=1 approved"
                                " post was not sent, because the channel was switched off at the planned time action=waiting"));
    CHECK(test, !missed_sys_said(test, POSTING_TOOL_ALERTS, "kind=post_missed"));
    CHECK(test, missed_sys_said(test, POSTING_TOOL_WAITING, missed_sys_advice));
    missed_sys_check_rows(test, "the channel was switched off; it was more than 6 h late");
}

static void missed_sys_check_settled(ctest_t *test) {
    CHECK(test, missed_sys_said(test, POSTING_TOOL_ALERTS, "alerts: 0 "));
    CHECK(test, missed_sys_said(test, POSTING_TOOL_WAITING, "waiting: 0\n"));
    CHECK(test, missed_sys_said(test, POSTING_TOOL_WAITING_ALL, "posts_missed count=0 "));
    CHECK_EQ_U64(test, missed_sys_counted(), 0u);
}

static void missed_sys_goes_once_with(ctest_t *test, bool expect_key_unknown) {
    missed_sys_plan(test, 60u);
    if (expect_key_unknown) {
        CHECK(test, missed_sys_said(test, POSTING_TOOL_ALERTS, "alerts: 1 "));
        CHECK(test, missed_sys_said(test, POSTING_TOOL_ALERTS, "kind=planned_key_unknown"));
        CHECK(test, !missed_sys_said(test, POSTING_TOOL_ALERTS, "kind=post_missed"));
        CHECK(test, missed_sys_said(test, POSTING_TOOL_WAITING, "waiting: 0\n"));
        CHECK(test, missed_sys_said(test, POSTING_TOOL_WAITING_ALL, "posts_missed count=0 "));
        CHECK_EQ_U64(test, missed_sys_counted(), 0u);
    } else {
        missed_sys_check_settled(test);
    }
    CHECK(test, posting_bench_restart(&missed_sys_bench));
    missed_sys_run(test, 30u);
    CHECK_EQ_U64(test, missed_sys_requests(), 0u);
    missed_sys_run(test, 60u);
    CHECK_EQ_U64(test, missed_sys_requests(), 1u);
    CHECK(test, posting_bench_restart(&missed_sys_bench));
    missed_sys_run(test, 120u);
    CHECK_EQ_U64(test, missed_sys_requests(), 1u);
    CHECK(test, missed_sys_said(test, POSTING_TOOL_SHOW, " state=live"));
    missed_sys_check_settled(test);
}

static void missed_sys_goes_once(ctest_t *test) {
    missed_sys_goes_once_with(test, false);
}

static void t_missed_sys_missed_at_its_time_is_told_and_goes_once(ctest_t *test) {
    missed_sys_open(test, 1u);
    missed_sys_post(test, 100u);
    CHECK_EQ_I64(test, e2e_tick_kind(&missed_sys_bench, EDITORIAL_CLOCK_TICK, MISSED_SYS_LIMIT_S + 101u), EVSTEP_DONE);
    missed_sys_check_told(test, "it was more than 6 h late");
    CHECK(test, !missed_sys_said(test, POSTING_TOOL_ALERTS, "the server was not running"));
    missed_sys_goes_once_with(test, true);
}

static void t_missed_sys_refused_at_sending_is_told_and_goes_once(ctest_t *test) {
    missed_sys_open(test, 0u);
    missed_sys_post(test, 100u);
    missed_sys_run(test, 102u);
    CHECK_EQ_I64(test, e2e_tick_kind(&missed_sys_bench, EDITORIAL_CLOCK_TICK, MISSED_SYS_LIMIT_S), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_set_switch(&missed_sys_bench, 1u, 1u), EVSTEP_DONE);
    missed_sys_run(test, 3u);
    CHECK_EQ_U64(test, missed_sys_requests(), 0u);
    CHECK_EQ_U64(test, e2e_area_count_kind(&missed_sys_bench, EDITORIAL_POST_MISSED), 1u);
    missed_sys_check_not_sent(test);
    CHECK(test, posting_bench_restart(&missed_sys_bench));
    missed_sys_check_not_sent(test);
    missed_sys_goes_once(test);
}

static void t_missed_sys_an_outage_is_named(ctest_t *test) {
    missed_sys_open(test, 1u);
    missed_sys_post(test, 100u);
    simclock_advance(&missed_sys_bench.clock, (uint64_t)(MISSED_SYS_LIMIT_S + 200u) * 1000u);
    missed_sys_bench.tick_at_s += MISSED_SYS_LIMIT_S + 200u;
    CHECK(test, posting_bench_restart(&missed_sys_bench));
    missed_sys_run(test, 2u);
    missed_sys_check_told(test, "the server was not running; it was more than 6 h late");
    missed_sys_goes_once_with(test, true);
}

static void t_missed_sys_a_withdrawn_post_is_not_listed_any_more(ctest_t *test) {
    posting_bench_call call = {.num = MISSED_SYS_NUM, .rev = 1u, .person = 9u, .actor = 2u, .text = ""};
    missed_sys_open(test, 0u);
    missed_sys_post(test, 100u);
    missed_sys_run(test, 102u);
    CHECK_EQ_I64(test, e2e_tick_kind(&missed_sys_bench, EDITORIAL_CLOCK_TICK, MISSED_SYS_LIMIT_S), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_set_switch(&missed_sys_bench, 1u, 1u), EVSTEP_DONE);
    missed_sys_run(test, 3u);
    missed_sys_check_not_sent(test);
    CHECK_EQ_I64(test, posting_bench_withdraw(&missed_sys_bench, &call), EVSTEP_DONE);
    missed_sys_check_settled(test);
    missed_sys_run(test, 60u);
    CHECK_EQ_U64(test, missed_sys_requests(), 0u);
}

static void t_missed_sys_a_restart_before_the_switch_on_is_not_blamed(ctest_t *test) {
    missed_sys_open(test, 0u);
    missed_sys_post(test, 100u);
    missed_sys_run(test, 102u);
    simclock_advance(&missed_sys_bench.clock, (uint64_t)(MISSED_SYS_LIMIT_S + 200u) * 1000u);
    missed_sys_bench.tick_at_s += MISSED_SYS_LIMIT_S + 200u;
    CHECK(test, posting_bench_restart(&missed_sys_bench));
    missed_sys_run(test, 2u);
    CHECK_EQ_I64(test, e2e_set_switch(&missed_sys_bench, 1u, 1u), EVSTEP_DONE);
    missed_sys_run(test, 3u);
    CHECK_EQ_U64(test, missed_sys_requests(), 0u);
    missed_sys_check_not_sent(test);
    missed_sys_goes_once(test);
}

static void t_missed_sys_an_event_that_is_over_closes_its_rows(ctest_t *test) {
    missed_sys_open(test, 0u);
    missed_sys_event_s = 7200u;
    missed_sys_post(test, 100u);
    missed_sys_run(test, 102u);
    CHECK_EQ_I64(test, e2e_tick_kind(&missed_sys_bench, EDITORIAL_CLOCK_TICK, 7200u + 86400u), EVSTEP_DONE);
    CHECK(test, missed_sys_said(test, POSTING_TOOL_WAITING, "waiting: 0\n"));
    CHECK_EQ_I64(test, e2e_set_switch(&missed_sys_bench, 1u, 1u), EVSTEP_DONE);
    missed_sys_run(test, 3u);
    CHECK_EQ_U64(test, missed_sys_requests(), 0u);
    CHECK(test, missed_sys_said(test, POSTING_TOOL_WAITING, "waiting: 0\n"));
    CHECK(test, missed_sys_said(test, POSTING_TOOL_WAITING_ALL, "posts_missed count=0 "));
    CHECK(test, missed_sys_said(test, POSTING_TOOL_ALERTS, "action=none do=nothing, the events have begun or are over\n"));
    CHECK(test, missed_sys_said(test, POSTING_TOOL_SHOW, "do: the event is over, nothing to do\n"));
    CHECK_EQ_I64(test, e2e_tick_kind(&missed_sys_bench, EDITORIAL_CLOCK_TICK, 604800u), EVSTEP_DONE);
    CHECK(test, missed_sys_said(test, POSTING_TOOL_ALERTS, "alerts: 0 "));
    CHECK_EQ_U64(test, missed_sys_requests(), 0u);
}

static void t_missed_sys_a_switched_off_channel_waits_and_is_told(ctest_t *test) {
    missed_sys_open(test, 0u);
    missed_sys_post(test, 100u);
    CHECK(test, missed_sys_said(test, POSTING_TOOL_WAITING, "waiting: 0\n"));
    missed_sys_run(test, 102u);
    CHECK(test, missed_sys_said(test, POSTING_TOOL_WAITING, "waiting: 1\n"));
    CHECK(test, missed_sys_said(test, POSTING_TOOL_WAITING,
                                " post=10000000000000000000000000000007 rev=1 ch=1 state=waits, the channel is switched off"
                                " action=switch_set channel=1"));
    CHECK(test, missed_sys_said(test, POSTING_TOOL_SHOW, " state=waits, the channel is switched off"));
    CHECK(test, missed_sys_said(test, POSTING_TOOL_ALERTS,
                                "alert kind=posts_held channel=1 severity=info count=1 reason=1 approved post waits since its planned time and can"
                                " still go out by itself, because the channel is switched off action=switch_set channel=1 do="));
    CHECK_EQ_I64(test, e2e_set_switch(&missed_sys_bench, 1u, 1u), EVSTEP_DONE);
    missed_sys_run(test, 5u);
    CHECK_EQ_U64(test, missed_sys_requests(), 1u);
    missed_sys_check_settled(test);
}

CTEST_SUITE("posting_missed_system",
            {"missed_at_its_time_is_told_and_goes_once", t_missed_sys_missed_at_its_time_is_told_and_goes_once},
            {"refused_at_sending_is_told_and_goes_once", t_missed_sys_refused_at_sending_is_told_and_goes_once},
            {"an_outage_is_named", t_missed_sys_an_outage_is_named},
            {"a_withdrawn_post_is_not_listed_any_more", t_missed_sys_a_withdrawn_post_is_not_listed_any_more},
            {"a_restart_before_the_switch_on_is_not_blamed", t_missed_sys_a_restart_before_the_switch_on_is_not_blamed},
            {"an_event_that_is_over_closes_its_rows", t_missed_sys_an_event_that_is_over_closes_its_rows},
            {"a_switched_off_channel_waits_and_is_told", t_missed_sys_a_switched_off_channel_waits_and_is_told})
