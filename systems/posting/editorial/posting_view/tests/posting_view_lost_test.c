#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_bench.h"

enum { VIEW_LOST_CHANNEL = 2, VIEW_LOST_SHOW = 1 };

static posting_view_bench view_lost_bench;
static int64_t view_lost_time_us;

static void view_lost_fold(ctest_t *test, uint16_t kind, uint32_t len, const void *payload) {
    ev_head head = {.kind = kind, .len = len, .time_us = view_lost_time_us};
    CHECK(test, posting_alerts_fold(posting_view_bench_alerts(), &head, payload));
}

static void view_lost_open(ctest_t *test, uint8_t post_state, int64_t due_after_s) {
    posting_view_bench_post_spec post = {.num = 1, .channel = VIEW_LOST_CHANNEL, .state = post_state, .text = "x",
                                         .stamp_us = POSTING_VIEW_BENCH_BASE_US};
    editorial_post_scheduled plan = {.revision = 1u, .channel = VIEW_LOST_CHANNEL,
                                     .due_utc = POSTING_VIEW_BENCH_BASE_US / 1000000 + due_after_s};
    editorial_post_stale stale = {.revision = 1u, .reason = EDITORIAL_STALE_RULE_CHANGED};
    view_lost_time_us = POSTING_VIEW_BENCH_BASE_US;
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

static void view_lost_waits(ctest_t *test) {
    editorial_pub_waits_person waits = {.channel = VIEW_LOST_CHANNEL, .reason = EDITORIAL_WAIT_UNKNOWN};
    posting_view_bench_id(waits.pub_id, 0x30u, 1u);
    view_lost_fold(test, EDITORIAL_PUB_WAITS_PERSON, sizeof waits, &waits);
}

static void view_lost_gives_up(ctest_t *test, uint32_t looks) {
    channels_alert lost = {.channel = VIEW_LOST_CHANNEL, .reason = CHANNELS_ALERT_UNKNOWN_GAVE_UP, .failure_count = looks};
    posting_view_bench_id(lost.pub_id, 0x30u, 1u);
    view_lost_time_us = POSTING_VIEW_BENCH_BASE_US + 3600000000;
    view_lost_fold(test, CHANNELS_ALERT, sizeof lost, &lost);
    view_lost_waits(test);
}

static void t_view_lost_alerts_tell_how_often_simple_looked(ctest_t *test) {
    editorial_pub_due due = {.channel = VIEW_LOST_CHANNEL, .mode = 1u, .revision = 1u};
    view_lost_open(test, EDITORIAL_POST_DRAFT, 86400);
    posting_view_bench_id(due.pub_id, 0x30u, 1u);
    posting_view_bench_id(due.post_id, 0x10u, 1u);
    view_lost_fold(test, EDITORIAL_PUB_DUE, sizeof due, &due);
    view_lost_waits(test);
    view_lost_gives_up(test, 5u);
    CHECK(test, view_lost_says(test, POSTING_TOOL_ALERTS, "the post may be online; Simple looked 5 times, last at 2027-01-15 09:00Z, and could not"));
    CHECK(test, view_lost_says(test, POSTING_TOOL_ALERTS, ", and could not settle it "));
    view_lost_gives_up(test, 0u);
    CHECK(test, view_lost_says(test, POSTING_TOOL_ALERTS, "the post may be online"));
    CHECK(test, !view_lost_says(test, POSTING_TOOL_ALERTS, "Simple looked"));
}

static void view_lost_answer(ctest_t *test, uint8_t state, int64_t due_utc) {
    static const posting_view_bench_pub_spec PUB = {.num = 1u, .channel = VIEW_LOST_CHANNEL, .state = EDITORIAL_PUB_DUE_STATE};
    editorial_pub_due due = {.channel = VIEW_LOST_CHANNEL, .mode = 1u, .revision = 1u};
    channels_alert lost = {.channel = VIEW_LOST_CHANNEL, .reason = CHANNELS_ALERT_UNKNOWN_GAVE_UP};
    publications_record *pub = &posting_view_bench_pubs()->records[0];
    view_lost_open(test, EDITORIAL_POST_DRAFT, 86400);
    posting_view_bench_seed_pub(&PUB);
    pub->state = state;
    pub->due_utc = due_utc;
    pub->reason = state == EDITORIAL_PUB_WAITS_PERSON_STATE ? EDITORIAL_WAIT_UNKNOWN : 0u;
    posting_view_bench_id(due.pub_id, 0x30u, 1u);
    posting_view_bench_id(due.post_id, 0x10u, 1u);
    memcpy(lost.pub_id, due.pub_id, EDITORIAL_ID_BYTES);
    view_lost_fold(test, EDITORIAL_PUB_DUE, sizeof due, &due);
    view_lost_fold(test, CHANNELS_ALERT, sizeof lost, &lost);
}

static void t_view_lost_answer_to_a_send_is_no_deletion(ctest_t *test) {
    static const uint8_t STATES[3] = {EDITORIAL_PUB_DUE_STATE, EDITORIAL_PUB_IN_FLIGHT_STATE, EDITORIAL_PUB_UNKNOWN_STATE};
    for (uint32_t index = 0; index < 3u; index++) {
        view_lost_answer(test, STATES[index], 1800000000);
        CHECK(test, view_lost_says(test, POSTING_TOOL_ALERTS, "reason=the channel gave no clear answer; the post may be online first_utc="));
        CHECK(test, view_lost_says(test, POSTING_TOOL_ALERTS, " action=show post_id="));
        CHECK(test, view_lost_says(test, POSTING_TOOL_ALERTS, " do=nothing yet: wait a minute, then call alerts again; it then names resolve"));
        CHECK(test, !view_lost_says(test, POSTING_TOOL_ALERTS, " action=withdraw") && !view_lost_says(test, POSTING_TOOL_ALERTS, "answer to a deletion"));
        view_lost_answer(test, STATES[index], 0);
        CHECK(test, view_lost_says(test, POSTING_TOOL_ALERTS,
                                   "reason=the channel's answer was lost; the old text is online, the new one may be first_utc="));
    }
}

static void t_view_lost_answer_is_settled_as_soon_as_it_can_be(ctest_t *test) {
    view_lost_answer(test, EDITORIAL_PUB_WAITS_PERSON_STATE, 1800000000);
    CHECK(test, view_lost_says(test, POSTING_TOOL_ALERTS, "kind=unknown_gave_up "));
    CHECK(test, view_lost_says(test, POSTING_TOOL_ALERTS, " action=resolve pub_id=") && !view_lost_says(test, POSTING_TOOL_ALERTS, "nothing yet"));
}

static void t_view_lost_answer_to_a_deletion_stays_one(ctest_t *test) {
    view_lost_answer(test, EDITORIAL_PUB_LIVE_STATE, 1800000000);
    CHECK(test, view_lost_says(test, POSTING_TOOL_ALERTS, "reason=the channel's answer to a deletion was lost "));
    CHECK(test, view_lost_says(test, POSTING_TOOL_ALERTS, " action=resolve pub_id="));
}

CTEST_SUITE("posting_view_lost",
            {"answer_to_a_send_is_no_deletion", t_view_lost_answer_to_a_send_is_no_deletion},
            {"answer_is_settled_as_soon_as_it_can_be", t_view_lost_answer_is_settled_as_soon_as_it_can_be},
            {"answer_to_a_deletion_stays_one", t_view_lost_answer_to_a_deletion_stays_one},
            {"alerts_tell_how_often_simple_looked", t_view_lost_alerts_tell_how_often_simple_looked},
            {"alert_says_when_the_time_has_passed", t_view_lost_alert_says_when_the_time_has_passed},
            {"plan_stands_in_show_whatever_the_state", t_view_lost_plan_stands_in_show_whatever_the_state})
