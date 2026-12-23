#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_bench.h"

enum { VIEW_LOST_CHANNEL = 2, VIEW_LOST_SHOW = 1 };

static posting_view_bench view_lost_bench;

static void view_lost_fold(ctest_t *test, uint16_t kind, uint32_t len, const void *payload) {
    ev_head head = {.kind = kind, .len = len, .time_us = POSTING_VIEW_BENCH_BASE_US};
    CHECK(test, posting_alerts_fold(posting_view_bench_alerts(), &head, payload));
}

static void view_lost_open(ctest_t *test, uint8_t post_state, int64_t due_after_s) {
    posting_view_bench_post_spec post = {.num = 1, .channel = VIEW_LOST_CHANNEL, .state = post_state, .text = "x",
                                         .stamp_us = POSTING_VIEW_BENCH_BASE_US};
    editorial_post_scheduled plan = {.revision = 1u, .channel = VIEW_LOST_CHANNEL,
                                     .due_utc = POSTING_VIEW_BENCH_BASE_US / 1000000 + due_after_s};
    editorial_post_stale stale = {.revision = 1u, .reason = EDITORIAL_STALE_RULE_CHANGED};
    CHECK(test, posting_view_bench_open(&view_lost_bench));
    posting_view_bench_seed_post(&post);
    posting_view_bench_id(plan.post_id, 0x10u, 1u);
    memcpy(stale.post_id, plan.post_id, EDITORIAL_ID_BYTES);
    view_lost_fold(test, EDITORIAL_POST_SCHEDULED, sizeof plan, &plan);
    view_lost_fold(test, EDITORIAL_POST_STALE, sizeof stale, &stale);
}

static bool view_lost_says(ctest_t *test, uint8_t action, const char *words) {
    editorial_posting_answered ans = {.call = {.ticket = {.conn = 1, .person = 1, .caller = 1},
                                               .address = {.system = 1, .slot = 1}},
                                      .action = action, .outcome = 1, .has_blob = 1, .count = 16u};
    posting_view_bench_id(ans.post_id, 0x10u, 1u);
    CHECK_EQ_I64(test, posting_view_bench_render(&view_lost_bench, &ans, NULL, 0), EVTEST_OK);
    return strstr(view_lost_bench.rendered, words) != NULL;
}

static void t_view_lost_alert_says_when_the_time_has_passed(ctest_t *test) {
    view_lost_open(test, EDITORIAL_POST_STALE_STATE, 86400);
    CHECK(test, view_lost_says(test, POSTING_TOOL_ALERTS, "reason=a rule of the plan changed after the approval. planned="));
    CHECK(test, view_lost_says(test, POSTING_TOOL_ALERTS, " action=edit post_id="));
    CHECK(test, !view_lost_says(test, POSTING_TOOL_ALERTS, "the time has passed"));
    view_lost_open(test, EDITORIAL_POST_STALE_STATE, 0);
    CHECK(test, view_lost_says(test, POSTING_TOOL_ALERTS, ", the time has passed first_utc="));
}

static void t_view_lost_plan_stands_in_show_whatever_the_state(ctest_t *test) {
    static const uint8_t states[3] = {EDITORIAL_POST_STALE_STATE, EDITORIAL_POST_DRAFT, EDITORIAL_POST_APPROVED_STATE};
    for (uint32_t index = 0; index < 3u; index++) {
        view_lost_open(test, states[index], 86400);
        CHECK(test, view_lost_says(test, VIEW_LOST_SHOW, "\nplan lost, it was planned for "));
        CHECK(test, view_lost_says(test, VIEW_LOST_SHOW, ": a rule of the plan changed after the approval.\n"));
    }
}

CTEST_SUITE("posting_view_lost",
            {"alert_says_when_the_time_has_passed", t_view_lost_alert_says_when_the_time_has_passed},
            {"plan_stands_in_show_whatever_the_state", t_view_lost_plan_stands_in_show_whatever_the_state})
