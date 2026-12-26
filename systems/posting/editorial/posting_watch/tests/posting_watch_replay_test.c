#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_bench.h"

static posting_view_bench replay_bench;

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

typedef struct posting_watch_replay_texts {
    char alerts[POSTING_VIEW_BENCH_TEXT_MAX];
    char where[POSTING_VIEW_BENCH_TEXT_MAX];
    char waiting[POSTING_VIEW_BENCH_TEXT_MAX];
    char refused[POSTING_VIEW_BENCH_TEXT_MAX];
} posting_watch_replay_texts;

static posting_watch_replay_texts replay_first;
static posting_watch_replay_texts replay_second;

static void posting_watch_replay_keep(ctest_t *test, const editorial_posting_answered *answer,
                                      char kept[POSTING_VIEW_BENCH_TEXT_MAX]) {
    CHECK_EQ_I64(test, posting_view_bench_render(&replay_bench, answer, NULL, 0), EVTEST_OK);
    CHECK_EQ_U64(test, posting_view_bench_count(&replay_bench, EDITORIAL_CALL_REPLY), 1u);
    memcpy(kept, replay_bench.rendered, replay_bench.rendered_len + 1u);
}

static void posting_watch_replay_run(ctest_t *test, posting_watch_replay_texts *kept) {
    editorial_posting_answered ans = posting_watch_replay_answer(POSTING_TOOL_ALERTS, POSTING_OUTCOME_OK);
    posting_watch_replay_keep(test, &ans, kept->alerts);
    ans = posting_watch_replay_answer(POSTING_TOOL_WHERE, POSTING_OUTCOME_OK);
    posting_watch_replay_keep(test, &ans, kept->where);
    ans = posting_watch_replay_answer(POSTING_TOOL_WAITING, POSTING_OUTCOME_OK);
    posting_watch_replay_keep(test, &ans, kept->waiting);
    ans = posting_watch_replay_answer(POSTING_TOOL_ALERTS, POSTING_OUTCOME_REFUSED);
    ans.reason = POSTING_REASON_POST_NOT_FOUND;
    posting_watch_replay_keep(test, &ans, kept->refused);
}

static void t_replay_alerts_and_where_produce_identical_replies(ctest_t *test) {
    posting_watch_replay_seed(test);
    posting_watch_replay_run(test, &replay_first);
    posting_watch_replay_seed(test);
    posting_watch_replay_run(test, &replay_second);
    CHECK_EQ_STR(test, replay_second.alerts, replay_first.alerts);
    CHECK_EQ_STR(test, replay_second.where, replay_first.where);
    CHECK_EQ_STR(test, replay_second.waiting, replay_first.waiting);
    CHECK_EQ_STR(test, replay_second.refused, replay_first.refused);
    CHECK(test, strstr(replay_first.alerts, "alerts: 1 dropped=0\n") != NULL);
    CHECK(test, strstr(replay_first.where, "where: 20000000000000000000000000000007\n") != NULL);
}

CTEST_SUITE("posting_watch_replay",
            {"replay_alerts_and_where_produce_identical_replies", t_replay_alerts_and_where_produce_identical_replies})
