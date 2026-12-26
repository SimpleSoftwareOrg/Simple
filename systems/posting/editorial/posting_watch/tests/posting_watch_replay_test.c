#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_bench.h"

static posting_view_bench replay_bench;
static char replay_first_alerts[POSTING_VIEW_BENCH_TEXT_MAX];
static char replay_first_where[POSTING_VIEW_BENCH_TEXT_MAX];
static char replay_first_waiting[POSTING_VIEW_BENCH_TEXT_MAX];
static char replay_first_refused[POSTING_VIEW_BENCH_TEXT_MAX];

static editorial_posting_answered posting_watch_replay_answer(uint8_t action, uint8_t outcome) {
    editorial_posting_answered ans;
    memset(&ans, 0, sizeof ans);
    ans.call.ticket = (call_ticket){.conn = 1u, .person = 1u, .caller = 1u};
    ans.call.address = (call_address){.system = 1u, .slot = 1u};
    ans.action = action;
    ans.outcome = outcome;
    posting_view_bench_id(ans.event_id, 0x20u, 7u);
    return ans;
}

static void posting_watch_replay_seed(ctest_t *test) {
    posting_view_bench_post_spec spec = {.num = 7u, .channel = 1u, .state = EDITORIAL_POST_DRAFT,
                                         .text = "Replay event", .stamp_us = POSTING_VIEW_BENCH_BASE_US};
    posting_alert_record alert = {.kind = POSTING_ALERT_DRAFT_WAIT, .channel = 1u, .active = 1u,
                                  .count = 1u, .last_us = POSTING_VIEW_BENCH_BASE_US};
    CHECK(test, posting_view_bench_open(&replay_bench));
    posting_view_bench_seed_post(&spec);
    posting_view_bench_id(alert.post_id, 0x10u, 7u);
    posting_view_bench_id(alert.subject, 0x10u, 7u);
    posting_view_bench_alerts()->records[0] = alert;
}

static void posting_watch_replay_run(ctest_t *test, char alerts_out[POSTING_VIEW_BENCH_TEXT_MAX],
                                     char where_out[POSTING_VIEW_BENCH_TEXT_MAX],
                                     char waiting_out[POSTING_VIEW_BENCH_TEXT_MAX],
                                     char refused_out[POSTING_VIEW_BENCH_TEXT_MAX]) {
    editorial_posting_answered ans = posting_watch_replay_answer(POSTING_TOOL_ALERTS, POSTING_OUTCOME_OK);
    CHECK_EQ_I64(test, posting_view_bench_render(&replay_bench, &ans, NULL, 0), EVTEST_OK);
    CHECK_EQ_U64(test, posting_view_bench_count(&replay_bench, EDITORIAL_CALL_REPLY), 1u);
    memcpy(alerts_out, replay_bench.rendered, replay_bench.rendered_len + 1u);
    ans = posting_watch_replay_answer(POSTING_TOOL_WHERE, POSTING_OUTCOME_OK);
    CHECK_EQ_I64(test, posting_view_bench_render(&replay_bench, &ans, NULL, 0), EVTEST_OK);
    CHECK_EQ_U64(test, posting_view_bench_count(&replay_bench, EDITORIAL_CALL_REPLY), 1u);
    memcpy(where_out, replay_bench.rendered, replay_bench.rendered_len + 1u);
    ans = posting_watch_replay_answer(POSTING_TOOL_WAITING, POSTING_OUTCOME_OK);
    CHECK_EQ_I64(test, posting_view_bench_render(&replay_bench, &ans, NULL, 0), EVTEST_OK);
    CHECK_EQ_U64(test, posting_view_bench_count(&replay_bench, EDITORIAL_CALL_REPLY), 1u);
    memcpy(waiting_out, replay_bench.rendered, replay_bench.rendered_len + 1u);
    ans = posting_watch_replay_answer(POSTING_TOOL_ALERTS, POSTING_OUTCOME_REFUSED);
    ans.reason = POSTING_REASON_POST_NOT_FOUND;
    CHECK_EQ_I64(test, posting_view_bench_render(&replay_bench, &ans, NULL, 0), EVTEST_OK);
    CHECK_EQ_U64(test, posting_view_bench_count(&replay_bench, EDITORIAL_CALL_REPLY), 1u);
    memcpy(refused_out, replay_bench.rendered, replay_bench.rendered_len + 1u);
}

static void t_replay_alerts_and_where_produce_identical_replies(ctest_t *test) {
    static char second_alerts_buf[POSTING_VIEW_BENCH_TEXT_MAX];
    static char second_where_buf[POSTING_VIEW_BENCH_TEXT_MAX];
    static char second_waiting_buf[POSTING_VIEW_BENCH_TEXT_MAX];
    static char second_refused_buf[POSTING_VIEW_BENCH_TEXT_MAX];
    posting_watch_replay_seed(test);
    posting_watch_replay_run(test, replay_first_alerts, replay_first_where,
                             replay_first_waiting, replay_first_refused);
    posting_watch_replay_seed(test);
    posting_watch_replay_run(test, second_alerts_buf, second_where_buf,
                             second_waiting_buf, second_refused_buf);
    CHECK_EQ_STR(test, second_alerts_buf, replay_first_alerts);
    CHECK_EQ_STR(test, second_where_buf, replay_first_where);
    CHECK_EQ_STR(test, second_waiting_buf, replay_first_waiting);
    CHECK_EQ_STR(test, second_refused_buf, replay_first_refused);
    CHECK(test, strstr(replay_first_alerts, "alerts: 1 dropped=0\n") != NULL);
    CHECK(test, strstr(replay_first_where, "where: 20000000000000000000000000000007\n") != NULL);
}

CTEST_SUITE("posting_watch_replay",
            {"replay_alerts_and_where_produce_identical_replies", t_replay_alerts_and_where_produce_identical_replies})
