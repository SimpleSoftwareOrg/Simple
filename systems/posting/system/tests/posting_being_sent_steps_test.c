#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/system/tests/posting_approval_kit.h"

enum { STEPS_PHOTO = 5, STEPS_SOON = POSTING_BENCH_START_UTC + 50, STEPS_FLAGS = EDITORIAL_CHAN_TWO_STEP | EDITORIAL_CHAN_HAS_ALBUM };

static const char STEPS_NOW[] = "it is being sent right now";
static const char STEPS_QUOTA[] = "{\"data\":[{\"quota_usage\":0,\"config\":{\"quota_total\":100}}]}";
static const char STEPS_CONTAINER[] = "{\"id\":\"container1\"}";
static const char STEPS_MEDIA[] = "{\"id\":\"media99\"}";

static bool steps_waits(ctest_t *test) {
    return approval_kit_tool(test, POSTING_TOOL_WAITING, "{}") && approval_kit_says(STEPS_NOW);
}

static void steps_zone_changes(ctest_t *test) {
    const editorial_rule_zone_set zone = {.std_offset_s = 10800, .dst_offset_s = 10800};
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_RULE_ZONE_SET, &zone, sizeof zone), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_tick_kind(approval_kit_bench(), EDITORIAL_CLOCK_TICK, 1), EVSTEP_DONE);
    CHECK_EQ_U64(test, approval_kit_post()->state, EDITORIAL_POST_STALE_STATE);
}

static void steps_to_the_container(ctest_t *test) {
    approval_kit_open(test, STEPS_PHOTO, STEPS_FLAGS);
    approval_kit_schedule(test, STEPS_PHOTO, STEPS_SOON);
    approval_kit_run_to_call(test);
    if (!e2e_area_has_request_text(approval_kit_bench(), "content_publishing_limit")) return;
    approval_kit_answer(test, STEPS_QUOTA);
    approval_kit_run_to_call(test);
}

static void steps_to_the_last_step(ctest_t *test) {
    steps_to_the_container(test);
    approval_kit_answer(test, STEPS_CONTAINER);
    CHECK_EQ_I64(test, e2e_tick_channels(approval_kit_bench(), 1), EVSTEP_DONE);
    CHECK(test, e2e_area_has_request_text(approval_kit_bench(), "media_publish"));
}

static void t_the_step_that_publishes_is_waited_for(ctest_t *test) {
    steps_to_the_last_step(test);
    steps_zone_changes(test);
    CHECK(test, steps_waits(test));
    CHECK(test, !approval_kit_approve(test));
    CHECK(test, approval_kit_says(STEPS_NOW));
    approval_kit_answer(test, STEPS_MEDIA);
    CHECK(test, !steps_waits(test));
    CHECK_EQ_U64(test, publications_at(posting_bench_pubs(approval_kit_bench()), 0)->state, EDITORIAL_PUB_LIVE_STATE);
}

static void t_between_the_steps_nobody_waits(ctest_t *test) {
    steps_to_the_container(test);
    steps_zone_changes(test);
    CHECK(test, steps_waits(test));
    approval_kit_answer(test, STEPS_CONTAINER);
    CHECK(test, !steps_waits(test));
    CHECK(test, approval_kit_says(" action=approve "));
}

static void t_a_refused_or_lost_last_step_leaves_a_step(ctest_t *test) {
    static const e2e_answer_spec ANSWERS[] = {{.status = 400, .exchanged = 1, .body = "{\"error\":{\"code\":100}}"},
                                              {.status = 503, .exchanged = 1, .body = "{}"}};
    static const char *const ROWS[] = {" action=approve ", "state=unknown"};
    for (size_t index = 0; index < sizeof ANSWERS / sizeof ANSWERS[0]; index++) {
        steps_to_the_last_step(test);
        steps_zone_changes(test);
        CHECK_EQ_I64(test, e2e_answer_latest_go(approval_kit_bench(), &ANSWERS[index]), EVSTEP_DONE);
        e2e_drain_editorial(approval_kit_bench(), 3);
        CHECK(test, !steps_waits(test));
        CHECK(test, approval_kit_says(ROWS[index]));
    }
}

static void t_a_withdrawal_during_the_last_step_says_what_follows(ctest_t *test) {
    steps_to_the_last_step(test);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, ""));
    CHECK(test, approval_kit_says(STEPS_NOW) && approval_kit_says("Simple cannot delete on this channel"));
    approval_kit_answer(test, STEPS_MEDIA);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    CHECK(test, approval_kit_says(" kind=pub_attention "));
}

static void t_after_a_withdrawal_during_the_last_step_the_new_text_waits(ctest_t *test) {
    uint32_t calls;
    steps_to_the_last_step(test);
    calls = approval_kit_calls();
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, ""));
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Changed\""));
    CHECK(test, approval_kit_approve(test));
    CHECK(test, !approval_kit_post_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\""));
    approval_kit_answer(test, STEPS_MEDIA);
    CHECK(test, !approval_kit_post_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\""));
    CHECK_EQ_U64(test, approval_kit_calls(), calls);
    CHECK(test, approval_kit_deleted_by_hand(test));
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\""));
}

CTEST_SUITE("posting_being_sent_steps",
            {"the_step_that_publishes_is_waited_for", t_the_step_that_publishes_is_waited_for},
            {"between_the_steps_nobody_waits", t_between_the_steps_nobody_waits},
            {"a_refused_or_lost_last_step_leaves_a_step", t_a_refused_or_lost_last_step_leaves_a_step},
            {"a_withdrawal_during_the_last_step_says_what_follows", t_a_withdrawal_during_the_last_step_says_what_follows},
            {"after_a_withdrawal_during_the_last_step_the_new_text_waits", t_after_a_withdrawal_during_the_last_step_the_new_text_waits})
